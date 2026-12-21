//! WebKit's style resolution on a [`domtree`] document: selector matching, the cascade, the style builder and computed
//! style, with media queries and viewport units measured against an [`Environment`] the caller gives ([`set_environment`]):
//! the viewport, page zoom, device pixel ratio, colour scheme and media type of the screen the page is shown on.
//!
//! No render tree, layout, page or animation runtime is linked. Values are computed values (what the cascade and the
//! style builder produce, as `getComputedStyle` reports them for an element without a box), never used values that
//! need a laid-out box.
//!
//! ```
//! use domtree::Document;
//! let doc = Document::new("http://example.test/");
//! cssstyle::set_viewport(&doc, 800, 600);
//! markdom::parse_html_document(&doc, "<style>p { margin-left: 2em; width: 10vw } \
//!     @media (min-width: 700px) { p { color: green } }</style><p>hi</p>").unwrap();
//! let p = doc.node().query_selector("p").unwrap().unwrap();
//! assert_eq!(cssstyle::computed_value(&p, "display").unwrap(), "block");
//! assert_eq!(cssstyle::computed_value(&p, "margin-left").unwrap(), "32px");
//! assert_eq!(cssstyle::computed_value(&p, "width").unwrap(), "80px");
//! assert_eq!(cssstyle::computed_value(&p, "color").unwrap(), "rgb(0, 128, 0)");
//! ```
//!
//! A document keeps up with changes made after its style was read: edits to the tree, to attributes and to `<style>` text,
//! and the CSSOM's own edits ([`cssom`]): inserting and deleting rules, changing declarations, disabling a sheet. The next
//! [`computed_value`] resolves again whatever the change touched.
//!
//! Every function runs after [`STYLE_LAYER`]. Ensure it (or call [`set_viewport`] or [`set_environment`]) before inserting
//! style sheets into a document: a style sheet inserted while no style layer is registered is not seen later.

use domtree::{Document, Node};
use margen_wtf::engine::{Initializer, NativePtr};
use std::os::raw::{c_char, c_int, c_uint};

// The native code calls the SVG classes, the CSS model and the font backend; name the crates so their static libraries
// are part of the link.
extern crate cssparse;
extern crate resload;
extern crate svgdom;
extern crate textshape;

extern "C" {
    fn margen_style_register_layer();
    fn margen_style_set_environment(document: *mut std::ffi::c_void, environment: *const RawEnvironment) -> c_int;
    fn margen_style_environment(document: *mut std::ffi::c_void, environment: *mut RawEnvironment) -> c_int;
    fn margen_style_computed_value(node: *mut std::ffi::c_void, name: *const c_char, len: usize, out_len: *mut usize, status: *mut c_int) -> *mut c_char;
    fn margen_style_sheet_rule_count(owner: *mut std::ffi::c_void, count: *mut c_uint) -> c_int;
    fn margen_style_sheet_insert_rule(owner: *mut std::ffi::c_void, rule: *const c_char, len: usize, index: c_uint, inserted: *mut c_uint) -> c_int;
    fn margen_style_sheet_delete_rule(owner: *mut std::ffi::c_void, index: c_uint) -> c_int;
    fn margen_style_sheet_disabled(owner: *mut std::ffi::c_void, disabled: *mut c_int) -> c_int;
    fn margen_style_sheet_set_disabled(owner: *mut std::ffi::c_void, disabled: c_int) -> c_int;
    fn margen_style_declaration_set_property(owner: *mut std::ffi::c_void, rule: c_int, name: *const c_char, name_len: usize, value: *const c_char, value_len: usize, priority: *const c_char, priority_len: usize) -> c_int;
    fn margen_style_declaration_remove_property(owner: *mut std::ffi::c_void, rule: c_int, name: *const c_char, name_len: usize) -> c_int;
    fn margen_style_declaration_property(owner: *mut std::ffi::c_void, rule: c_int, name: *const c_char, name_len: usize, out_len: *mut usize, status: *mut c_int) -> *mut c_char;
    fn free(ptr: *mut std::ffi::c_void);
}

/// The environment as the native side takes it (`MargenStyleEnvironment` in `shim/cssstyle_ffi.cpp`).
#[repr(C)]
struct RawEnvironment {
    width: u32,
    height: u32,
    page_zoom: f32,
    device_pixel_ratio: f32,
    color_scheme: c_int,
    media_type: c_int,
}

/// This crate's style layer, registered with the DOM's layer registry on the [engine thread](margen_wtf::engine) before
/// the crate's first call, after the DOM and the SVG namespace (whose elements the style layer styles). It also installs
/// the style theme (Adwaita's system colours and form control styles). The DOM asks the layer for style sheets, style
/// resolution and media queries; without it a document has no style. The integrated engine registers the same layer.
pub static STYLE_LAYER: Initializer = Initializer::new("cssstyle: the style layer", register_style_layer);

fn register_style_layer() {
    svgdom::SVG_NAMESPACE.ensure();
    // SAFETY: runs once, on the engine thread, with the DOM ready.
    unsafe { margen_style_register_layer() }
}

/// Runs `job` on the engine thread, after the style layer is registered.
fn run<T: Send>(job: impl FnOnce() -> T + Send) -> T {
    STYLE_LAYER.run(job)
}

/// Why a computed value could not be read.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum StyleError {
    /// The node is not an element in a document tree (only connected elements have computed style).
    NotStyled,
    /// No CSS property has this name.
    UnknownProperty,
}

/// The colour scheme a screen prefers: what the `prefers-color-scheme` media feature reports, what `color-scheme: light dark`
/// picks, and which half of `light-dark()` and of the system colours (`Canvas`, `CanvasText`, `LinkText`...) applies.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum ColorScheme {
    #[default]
    Light,
    Dark,
}

/// The media type style is measured for: which of `@media screen` and `@media print` match. Printing also ends page zoom,
/// as a browser's print preview does.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum MediaType {
    #[default]
    Screen,
    Print,
}

/// The screen and window a document without a host is styled for. Everything the cascade can ask of the outside world is
/// here; none of it comes from the document itself.
///
/// ```
/// use cssstyle::{ColorScheme, Environment};
/// let environment = Environment { color_scheme: ColorScheme::Dark, device_pixel_ratio: 2.0, ..Environment::new(1280, 720) };
/// assert_eq!(environment.page_zoom, 1.0);
/// ```
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Environment {
    /// The viewport width, in device independent pixels before page zoom. The page sees `width / page_zoom` CSS pixels
    /// (`window.innerWidth`): the `vw` unit and the `width` media feature measure that.
    pub width: u32,
    /// The viewport height, measured the same way as `width`.
    pub height: u32,
    /// The page zoom: 1.0 is 100%, 2.0 is 200%. Zooming in leaves less room: a page at 200% in an 800 pixel wide window
    /// sees 400 CSS pixels. Computed values stay in CSS pixels.
    pub page_zoom: f32,
    /// Device pixels per device independent pixel (`window.devicePixelRatio`, the `resolution` media feature). Borders
    /// are snapped to whole device pixels, so the thinnest border is `1 / device_pixel_ratio` pixels.
    pub device_pixel_ratio: f32,
    /// The preferred colour scheme.
    pub color_scheme: ColorScheme,
    /// The media type.
    pub media_type: MediaType,
}

impl Environment {
    /// A screen of `width` x `height` at 100% zoom, a device pixel ratio of 1, a light colour scheme and the `screen`
    /// media type.
    pub fn new(width: u32, height: u32) -> Environment {
        Environment { width, height, page_zoom: 1.0, device_pixel_ratio: 1.0, color_scheme: ColorScheme::Light, media_type: MediaType::Screen }
    }

    fn to_raw(self) -> RawEnvironment {
        RawEnvironment {
            width: self.width,
            height: self.height,
            page_zoom: self.page_zoom,
            device_pixel_ratio: self.device_pixel_ratio,
            color_scheme: (self.color_scheme == ColorScheme::Dark) as c_int,
            media_type: (self.media_type == MediaType::Print) as c_int,
        }
    }

    fn from_raw(raw: &RawEnvironment) -> Environment {
        Environment {
            width: raw.width,
            height: raw.height,
            page_zoom: raw.page_zoom,
            device_pixel_ratio: raw.device_pixel_ratio,
            color_scheme: if raw.color_scheme != 0 { ColorScheme::Dark } else { ColorScheme::Light },
            media_type: if raw.media_type != 0 { MediaType::Print } else { MediaType::Screen },
        }
    }
}

/// Why an environment was refused.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct InvalidEnvironment;

/// Gives `document` the screen and window `environment` describes, replacing an earlier one. Until a document has one it
/// has no viewport: viewport units compute to zero and media queries with viewport features do not match. Styles computed so
/// far are resolved again on their next read.
///
/// `page_zoom` and `device_pixel_ratio` must be above zero.
pub fn set_environment(document: &Document, environment: &Environment) -> Result<(), InvalidEnvironment> {
    let node = document.node();
    let target = NativePtr::new(node.as_ptr());
    let raw = environment.to_raw();
    // Documents of the domtree crate have no host, so the environment always applies; it is refused only when a factor is
    // not above zero.
    let applied = run(move || unsafe { margen_style_set_environment(target.get(), &raw) });
    if applied == 1 { Ok(()) } else { Err(InvalidEnvironment) }
}

/// The environment `document` was given, or `None` when it has none yet.
pub fn environment(document: &Document) -> Option<Environment> {
    let node = document.node();
    let target = NativePtr::new(node.as_ptr());
    run(move || {
        let mut raw = RawEnvironment { width: 0, height: 0, page_zoom: 1.0, device_pixel_ratio: 1.0, color_scheme: 0, media_type: 0 };
        let found = unsafe { margen_style_environment(target.get(), &mut raw) };
        (found == 1).then(|| Environment::from_raw(&raw))
    })
}

/// Gives `document` a viewport of `width` x `height` CSS pixels: what viewport-percentage units (`vw`, `vh`, `vmin`...)
/// and the viewport media features (`width`, `height`, `aspect-ratio`, `orientation`...) measure. A document that has no
/// environment yet gets a screen at 100% zoom, a device pixel ratio of 1 and a light colour scheme; one that has keeps
/// its other settings. Styles computed so far are resolved again on their next read. See [`set_environment`] for the
/// rest of the settings.
pub fn set_viewport(document: &Document, width: u32, height: u32) {
    let environment = Environment { width, height, ..environment(document).unwrap_or(Environment::new(width, height)) };
    set_environment(document, &environment).expect("a viewport keeps the factors of an environment that was accepted");
}

/// Copies a string the native side allocated and frees it. Runs on the engine thread, inside the job that got it.
fn take(ptr: *mut c_char, len: usize) -> String {
    let s = unsafe { String::from_utf8_lossy(std::slice::from_raw_parts(ptr as *const u8, len)).into_owned() };
    unsafe { free(ptr as *mut std::ffi::c_void) };
    s
}

/// The computed value of `property` for `element`, serialized as `getComputedStyle` serializes it: a longhand
/// (`margin-left`), a shorthand (`margin`) or a custom property (`--accent`, empty when it has no value).
///
/// The element's style, and its ancestors' when they have none yet or it is out of date, is resolved first.
pub fn computed_value(element: &Node, property: &str) -> Result<String, StyleError> {
    let target = NativePtr::new(element.as_ptr());
    run(move || {
        let (mut len, mut status) = (0usize, 0 as c_int);
        let ptr = unsafe { margen_style_computed_value(target.get(), property.as_ptr() as *const c_char, property.len(), &mut len, &mut status) };
        match status {
            0 => Ok(take(ptr, len)),
            1 => Err(StyleError::NotStyled),
            _ => Err(StyleError::UnknownProperty),
        }
    })
}

/// The CSSOM edits that change style, on the sheets of `<style>` elements and on `element.style`.
///
/// Every edit is the web's own (`CSSStyleSheet.insertRule`, `CSSStyleDeclaration.setProperty`...), and the next
/// [`computed_value`] sees it: nothing needs to be told that style changed.
///
/// ```
/// use domtree::Document;
/// use cssstyle::cssom::StyleSheet;
/// let doc = Document::new("http://example.test/");
/// cssstyle::set_viewport(&doc, 800, 600);
/// markdom::parse_html_document(&doc, "<style>p { color: red }</style><p>hi</p>").unwrap();
/// let p = doc.node().query_selector("p").unwrap().unwrap();
/// assert_eq!(cssstyle::computed_value(&p, "color").unwrap(), "rgb(255, 0, 0)");
/// let style = doc.node().query_selector("style").unwrap().unwrap();
/// let sheet = StyleSheet::of(&style).unwrap();
/// sheet.insert_rule("p { color: blue }", 1).unwrap();
/// assert_eq!(cssstyle::computed_value(&p, "color").unwrap(), "rgb(0, 0, 255)");
/// ```
pub mod cssom {
    use super::*;
    use domtree::DomError;

    /// The result of a CSSOM edit: the `DOMException` code it throws (12 for `SyntaxError`, 1 for `IndexSizeError`...), or
    /// `-1` when the edit does not apply to the node (see [`DomError`]).
    pub type Result<T> = std::result::Result<T, DomError>;

    fn check(code: c_int) -> Result<()> {
        if code == 0 { Ok(()) } else { Err(DomError(code)) }
    }

    /// The style sheet of a `<style>` element (`HTMLStyleElement.sheet`).
    #[derive(Clone, Copy)]
    pub struct StyleSheet<'a> {
        owner: &'a Node,
    }

    impl<'a> StyleSheet<'a> {
        /// The sheet of `style_element`, or `None` when it is not a `<style>` element or has no sheet (a `<style>` that is
        /// not in a document has none).
        pub fn of(style_element: &'a Node) -> Option<StyleSheet<'a>> {
            let sheet = StyleSheet { owner: style_element };
            sheet.rule_count().ok().map(|_| sheet)
        }

        fn target(&self) -> NativePtr {
            NativePtr::new(self.owner.as_ptr())
        }

        /// `cssRules.length`.
        pub fn rule_count(&self) -> Result<u32> {
            let target = self.target();
            run(move || {
                let mut count: c_uint = 0;
                check(unsafe { margen_style_sheet_rule_count(target.get(), &mut count) }).map(|()| count)
            })
        }

        /// `insertRule(rule, index)`: parses one rule and inserts it before the rule at `index` (`rule_count()` appends).
        /// Returns the index it took.
        pub fn insert_rule(&self, rule: &str, index: u32) -> Result<u32> {
            let target = self.target();
            run(move || {
                let mut inserted: c_uint = 0;
                let code = unsafe { margen_style_sheet_insert_rule(target.get(), rule.as_ptr() as *const c_char, rule.len(), index, &mut inserted) };
                check(code).map(|()| inserted)
            })
        }

        /// `deleteRule(index)`.
        pub fn delete_rule(&self, index: u32) -> Result<()> {
            let target = self.target();
            run(move || check(unsafe { margen_style_sheet_delete_rule(target.get(), index) }))
        }

        /// `disabled`: a disabled sheet takes no part in the cascade.
        pub fn disabled(&self) -> Result<bool> {
            let target = self.target();
            run(move || {
                let mut disabled: c_int = 0;
                check(unsafe { margen_style_sheet_disabled(target.get(), &mut disabled) }).map(|()| disabled != 0)
            })
        }

        /// Sets `disabled`.
        pub fn set_disabled(&self, disabled: bool) -> Result<()> {
            let target = self.target();
            run(move || check(unsafe { margen_style_sheet_set_disabled(target.get(), disabled as c_int) }))
        }

        /// The declarations of the style rule at `index` (`cssRules[index].style`). Edits to them change the rule for every
        /// element it matches.
        pub fn rule_style(&self, index: u32) -> StyleDeclaration<'a> {
            StyleDeclaration { owner: self.owner, rule: index.min(i32::MAX as u32) as i32 }
        }
    }

    /// A block of declarations: a style rule's `style`, or an element's `style` attribute.
    #[derive(Clone, Copy)]
    pub struct StyleDeclaration<'a> {
        owner: &'a Node,
        /// The rule's index in the owner's sheet, or `-1` for the owner element's own `style`.
        rule: c_int,
    }

    /// `element.style`: the declarations of the element's `style` attribute.
    pub fn inline_style(element: &Node) -> StyleDeclaration<'_> {
        StyleDeclaration { owner: element, rule: -1 }
    }

    impl StyleDeclaration<'_> {
        fn target(&self) -> NativePtr {
            NativePtr::new(self.owner.as_ptr())
        }

        /// `setProperty(name, value)`. A value that does not parse for the property is ignored, as in a browser.
        pub fn set_property(&self, name: &str, value: &str) -> Result<()> {
            self.set_property_with_priority(name, value, "")
        }

        /// `setProperty(name, value, priority)`; `priority` is `"important"` or empty.
        pub fn set_property_with_priority(&self, name: &str, value: &str, priority: &str) -> Result<()> {
            let (target, rule) = (self.target(), self.rule);
            run(move || {
                check(unsafe {
                    margen_style_declaration_set_property(
                        target.get(),
                        rule,
                        name.as_ptr() as *const c_char,
                        name.len(),
                        value.as_ptr() as *const c_char,
                        value.len(),
                        priority.as_ptr() as *const c_char,
                        priority.len(),
                    )
                })
            })
        }

        /// `removeProperty(name)`.
        pub fn remove_property(&self, name: &str) -> Result<()> {
            let (target, rule) = (self.target(), self.rule);
            run(move || check(unsafe { margen_style_declaration_remove_property(target.get(), rule, name.as_ptr() as *const c_char, name.len()) }))
        }

        /// `getPropertyValue(name)`: the value as written in the declarations, empty when there is none.
        pub fn property(&self, name: &str) -> Result<String> {
            let (target, rule) = (self.target(), self.rule);
            run(move || {
                let (mut len, mut status) = (0usize, 0 as c_int);
                let ptr = unsafe { margen_style_declaration_property(target.get(), rule, name.as_ptr() as *const c_char, name.len(), &mut len, &mut status) };
                check(status).map(|()| take(ptr, len))
            })
        }
    }
}
