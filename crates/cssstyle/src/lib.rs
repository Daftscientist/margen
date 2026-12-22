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
//! and the CSSOM's own edits ([`cssom`]): inserting and deleting rules, changing declarations, disabling a sheet,
//! adopting constructed sheets. The next [`computed_value`] resolves again whatever the change touched. The [`cssom`]
//! module is the web's CSS object model on the same engine objects: `getComputedStyle()`, `document.styleSheets`,
//! `new CSSStyleSheet()` and `adoptedStyleSheets`, rules of every kind, `matchMedia()` with its change events and the
//! `CSS` namespace.
//!
//! Every function runs after [`STYLE_LAYER`]. Ensure it (or call [`set_viewport`] or [`set_environment`]) before inserting
//! style sheets into a document: a style sheet inserted while no style layer is registered is not seen later.

use domtree::{Document, Node};
use margen_wtf::engine::{Initializer, NativePtr};
use core::ffi::{c_char, c_int, c_uint};

// The native code calls the SVG classes, the CSS model and the font backend; name the crates so their static libraries
// are part of the link.
extern crate cssparse;
extern crate resload;
extern crate svgdom;
extern crate textshape;

/// The crate's C functions, generated from `include/margen/cssstyle.h` (see `margen_build::Ffi`). The safe API is
/// built on them; they are public for the crates above, whose generated declarations name the types they share.
#[doc(hidden)]
#[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code)]
pub mod sys {
    include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
}
use sys::*;

type RawEnvironment = margen_cssstyle_environment_values;

/// This crate's style layer, registered with the DOM's layer registry on the [engine thread](margen_wtf::engine) before
/// the crate's first call, after the DOM and the SVG namespace (whose elements the style layer styles). It also installs
/// the style theme (Adwaita's system colours and form control styles). The DOM asks the layer for style sheets, style
/// resolution and media queries; without it a document has no style. The integrated engine registers the same layer.
pub static STYLE_LAYER: Initializer = Initializer::new("cssstyle: the style layer", register_style_layer);

fn register_style_layer() {
    svgdom::SVG_NAMESPACE.ensure();
    // SAFETY: runs once, on the engine thread, with the DOM ready.
    unsafe { margen_cssstyle_register_layer() }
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
            page_zoom_factor: self.page_zoom,
            device_scale_factor: self.device_pixel_ratio,
            color_scheme: (self.color_scheme == ColorScheme::Dark) as c_int,
            media_type: (self.media_type == MediaType::Print) as c_int,
        }
    }

    fn from_raw(raw: &RawEnvironment) -> Environment {
        Environment {
            width: raw.width,
            height: raw.height,
            page_zoom: raw.page_zoom_factor,
            device_pixel_ratio: raw.device_scale_factor,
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
    let applied = run(move || unsafe { margen_cssstyle_set_environment(target.get(), &raw) });
    if applied == 1 { Ok(()) } else { Err(InvalidEnvironment) }
}

/// The environment `document` was given, or `None` when it has none yet.
pub fn environment(document: &Document) -> Option<Environment> {
    let node = document.node();
    let target = NativePtr::new(node.as_ptr());
    run(move || {
        let mut raw = RawEnvironment { width: 0, height: 0, page_zoom_factor: 1.0, device_scale_factor: 1.0, color_scheme: 0, media_type: 0 };
        let found = unsafe { margen_cssstyle_environment(target.get(), &mut raw) };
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
    let s = unsafe { String::from_utf8_lossy(core::slice::from_raw_parts(ptr as *const u8, len)).into_owned() };
    unsafe { margen_cssstyle_string_free(ptr) };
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
        let ptr = unsafe { margen_cssstyle_computed_value(target.get(), property.as_ptr() as *const c_char, property.len(), &mut len, &mut status) };
        match status {
            0 => Ok(take(ptr, len)),
            1 => Err(StyleError::NotStyled),
            _ => Err(StyleError::UnknownProperty),
        }
    })
}

/// The CSS object model: style sheets and their rules, declaration blocks, `getComputedStyle()`, `matchMedia()` and the
/// `CSS` namespace, as the web has them. Each type is a handle to WebCore's own object (`CSSStyleSheet`, `CSSRule`,
/// `CSSStyleDeclaration`, `MediaQueryList`), so what the web's CSSOM does, this does, and every edit is seen by the next
/// [`computed_value`](crate::computed_value) or computed style read: nothing needs to be told that style changed.
///
/// Names follow the web's, in snake case (`insertRule` is [`StyleSheet::insert_rule`], `document.styleSheets` is
/// [`style_sheets`]). Failures carry the `DOMException` code the web throws (see [`DomError`]).
///
/// ```
/// use domtree::Document;
/// use cssstyle::cssom::{self, StyleSheet, StyleSheetInit};
/// let doc = Document::new("http://example.test/");
/// cssstyle::set_viewport(&doc, 800, 600);
/// markdom::parse_html_document(&doc, "<style>p { color: red }</style><p>hi</p>").unwrap();
/// let p = doc.node().query_selector("p").unwrap().unwrap();
/// let style = cssom::get_computed_style(&p, "").unwrap();
/// assert_eq!(style.property("color").unwrap(), "rgb(255, 0, 0)");
///
/// // A rule inserted into the document's own sheet.
/// let sheet = &cssom::style_sheets(&doc.node())[0];
/// sheet.insert_rule("p { color: blue }", 1).unwrap();
/// assert_eq!(style.property("color").unwrap(), "rgb(0, 0, 255)");
///
/// // A constructed sheet, adopted by the document: it comes after the document's own sheets.
/// let theme = StyleSheet::new(&doc, &StyleSheetInit::default()).unwrap();
/// theme.replace_sync("p { color: green }").unwrap();
/// cssom::set_adopted_style_sheets(&doc.node(), &[theme]).unwrap();
/// assert_eq!(style.property("color").unwrap(), "rgb(0, 128, 0)");
///
/// // matchMedia, measured against the environment, and told when the answer changes.
/// let wide = cssom::match_media(&doc, "(min-width: 700px)").unwrap();
/// assert!(wide.matches());
/// let (sender, changes) = std::sync::mpsc::channel();
/// let _listener = wide.add_change_listener(move |change| sender.send(change.matches).unwrap());
/// cssstyle::set_viewport(&doc, 600, 600);
/// assert!(!wide.matches());
/// assert_eq!(changes.try_recv(), Ok(false));
/// ```
pub mod cssom {
    use super::*;
    pub use domtree::DomError;
    use core::ffi::c_void;

    /// The result of a CSSOM call: the `DOMException` code it throws (12 for `SyntaxError`, 1 for `IndexSizeError`, 7 for
    /// `NoModificationAllowedError`...), or [`NOT_APPLICABLE`] when the call does not apply to the object (see [`DomError`]).
    pub type Result<T> = core::result::Result<T, DomError>;

    /// The error of a call that does not apply to the object it was made on: a rule of a kind that has no declarations,
    /// a node that is not a document.
    pub const NOT_APPLICABLE: DomError = DomError(MARGEN_CSSSTYLE_NOT_APPLICABLE);

    fn check(code: c_int) -> Result<()> {
        if code == 0 { Ok(()) } else { Err(DomError(code)) }
    }

    /// A string result: `call` fills in the length and returns the native text, or null for the web's `null`.
    fn nullable(call: impl FnOnce(&mut usize) -> *mut c_char) -> Option<String> {
        let mut len = 0usize;
        let ptr = call(&mut len);
        (!ptr.is_null()).then(|| take(ptr, len))
    }

    fn text(call: impl FnOnce(&mut usize) -> *mut c_char) -> String {
        nullable(call).unwrap_or_default()
    }

    fn node_ptr(node: &Node) -> NativePtr {
        NativePtr::new(node.as_ptr())
    }

    // An owning handle to a WebCore CSSOM object: `Clone` takes another reference, `Drop` releases one, `==` is identity
    // (the same engine object, like `===` on the web).
    macro_rules! handle {
        ($(#[$doc:meta])* $name:ident, $raw:ty, $retain:ident, $release:ident) => {
            $(#[$doc])*
            pub struct $name {
                raw: NativePtr,
            }

            impl $name {
                /// Takes over the reference a native function returned; `None` for null.
                fn adopt(raw: *mut $raw) -> Option<$name> {
                    (!raw.is_null()).then(|| $name { raw: NativePtr::new(raw) })
                }
            }

            impl Clone for $name {
                fn clone(&self) -> $name {
                    let raw = self.raw;
                    run(move || {
                        unsafe { $retain(raw.get()) };
                    });
                    $name { raw }
                }
            }

            impl Drop for $name {
                fn drop(&mut self) {
                    let raw = self.raw;
                    run(move || unsafe { $release(raw.get()) });
                }
            }

            impl PartialEq for $name {
                fn eq(&self, other: &$name) -> bool {
                    self.raw == other.raw
                }
            }

            impl Eq for $name {}

            impl core::fmt::Debug for $name {
                fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
                    write!(f, "{}({:p})", stringify!($name), self.raw.get::<c_void>())
                }
            }
        };
    }

    handle!(
        /// A CSS style sheet (`CSSStyleSheet`): the sheet of a `<style>` element, one of `document.styleSheets`, or one
        /// built with [`StyleSheet::new`] and adopted.
        StyleSheet, margen_cssstyle_sheet, margen_cssstyle_sheet_retain, margen_cssstyle_sheet_release
    );
    handle!(
        /// A rule of a style sheet (`CSSRule` and its kinds: `CSSStyleRule`, `CSSMediaRule`, `CSSLayerBlockRule`...).
        Rule, margen_cssstyle_rule, margen_cssstyle_rule_retain, margen_cssstyle_rule_release
    );
    handle!(
        /// A block of declarations (`CSSStyleDeclaration`): a rule's `style`, an element's `style`, or a computed style
        /// ([`get_computed_style`]), which is read-only and always up to date.
        StyleDeclaration, margen_cssstyle_declaration, margen_cssstyle_declaration_retain, margen_cssstyle_declaration_release
    );
    handle!(
        /// A media query list (`MediaQueryList`), made by [`match_media`]. It answers for the document's environment and
        /// tells its change listeners when that answer changes.
        MediaQueryList, margen_cssstyle_media_query_list, margen_cssstyle_media_query_list_retain, margen_cssstyle_media_query_list_release
    );

    /// The options of [`StyleSheet::new`] (`CSSStyleSheetInit`).
    #[derive(Clone, Debug, Default, PartialEq, Eq)]
    pub struct StyleSheetInit {
        /// The URL relative URLs in the sheet resolve against (`baseURL`), itself resolved against the document's base
        /// URL; `None` uses the document's.
        pub base_url: Option<String>,
        /// The media the sheet applies to (`media`), as a media query list; empty for all.
        pub media: String,
        /// Whether the sheet starts disabled (`disabled`).
        pub disabled: bool,
    }

    impl StyleSheet {
        /// The sheet of a `<style>` element (`HTMLStyleElement.sheet`), or `None` when the node is not one or has no sheet
        /// (a `<style>` that is not in a document has none).
        pub fn of(style_element: &Node) -> Option<StyleSheet> {
            let target = node_ptr(style_element);
            run(move || StyleSheet::adopt(unsafe { margen_cssstyle_sheet_of(target.get()) }))
        }

        /// `new CSSStyleSheet(options)`: an empty sheet for `document`, with no owner node. It takes part in the cascade
        /// once a document or shadow root adopts it ([`set_adopted_style_sheets`]). Fails with `NotAllowedError` for a
        /// base URL that is not valid.
        pub fn new(document: &Document, init: &StyleSheetInit) -> Result<StyleSheet> {
            let target = node_ptr(&document.node());
            run(move || {
                let base = init.base_url.as_deref().unwrap_or("");
                let mut sheet = core::ptr::null_mut();
                check(unsafe {
                    margen_cssstyle_sheet_new(
                        target.get(),
                        init.base_url.is_some(),
                        base.as_ptr() as *const c_char,
                        base.len(),
                        init.media.as_ptr() as *const c_char,
                        init.media.len(),
                        init.disabled,
                        &mut sheet,
                    )
                })?;
                Ok(StyleSheet::adopt(sheet).expect("a constructed sheet"))
            })
        }

        /// `replaceSync(text)`: the rules of `text` replace the sheet's. Only for a constructed sheet (`NotAllowedError`
        /// otherwise). `@import` rules are dropped, as on the web.
        pub fn replace_sync(&self, text: &str) -> Result<()> {
            let raw = self.raw;
            run(move || check(unsafe { margen_cssstyle_sheet_replace_sync(raw.get(), text.as_ptr() as *const c_char, text.len()) }))
        }

        /// `cssRules.length`.
        pub fn rule_count(&self) -> u32 {
            let raw = self.raw;
            run(move || unsafe { margen_cssstyle_sheet_rule_count(raw.get()) })
        }

        /// `cssRules[index]`, or `None` past the end.
        pub fn rule(&self, index: u32) -> Option<Rule> {
            let raw = self.raw;
            run(move || Rule::adopt(unsafe { margen_cssstyle_sheet_rule(raw.get(), index) }))
        }

        /// `cssRules`: every rule, in order.
        pub fn rules(&self) -> Vec<Rule> {
            (0..self.rule_count()).filter_map(|index| self.rule(index)).collect()
        }

        /// `insertRule(rule, index)`: parses one rule and inserts it before the rule at `index` (`rule_count()` appends).
        /// Returns the index it took.
        pub fn insert_rule(&self, rule: &str, index: u32) -> Result<u32> {
            let raw = self.raw;
            run(move || {
                let mut inserted: c_uint = 0;
                check(unsafe { margen_cssstyle_sheet_insert_rule(raw.get(), rule.as_ptr() as *const c_char, rule.len(), index, &mut inserted) })
                    .map(|()| inserted)
            })
        }

        /// `deleteRule(index)`.
        pub fn delete_rule(&self, index: u32) -> Result<()> {
            let raw = self.raw;
            run(move || check(unsafe { margen_cssstyle_sheet_delete_rule(raw.get(), index) }))
        }

        /// The declarations of the style rule at `index` (`cssRules[index].style`); [`NOT_APPLICABLE`] when there is no
        /// rule there or it has no declarations.
        pub fn rule_style(&self, index: u32) -> Result<StyleDeclaration> {
            self.rule(index).and_then(|rule| rule.style()).ok_or(NOT_APPLICABLE)
        }

        /// `disabled`: a disabled sheet takes no part in the cascade.
        pub fn disabled(&self) -> bool {
            let raw = self.raw;
            run(move || unsafe { margen_cssstyle_sheet_disabled(raw.get()) })
        }

        /// Sets `disabled`.
        pub fn set_disabled(&self, disabled: bool) {
            let raw = self.raw;
            run(move || unsafe { margen_cssstyle_sheet_set_disabled(raw.get(), disabled) })
        }

        /// `media.mediaText`: the media the sheet applies to, empty for all.
        pub fn media_text(&self) -> String {
            let raw = self.raw;
            run(move || text(|len| unsafe { margen_cssstyle_sheet_media_text(raw.get(), len) }))
        }

        /// Sets `media.mediaText`.
        pub fn set_media_text(&self, media: &str) {
            let raw = self.raw;
            run(move || unsafe { margen_cssstyle_sheet_set_media_text(raw.get(), media.as_ptr() as *const c_char, media.len()) })
        }

        /// `title`, or `None` when the sheet has none.
        pub fn title(&self) -> Option<String> {
            let raw = self.raw;
            run(move || nullable(|len| unsafe { margen_cssstyle_sheet_title(raw.get(), len) }))
        }

        /// `href`: the URL of a linked sheet, `None` for an inline or constructed one.
        pub fn href(&self) -> Option<String> {
            let raw = self.raw;
            run(move || nullable(|len| unsafe { margen_cssstyle_sheet_href(raw.get(), len) }))
        }

        /// `ownerNode`: the `<style>` or `<link>` element, `None` for a constructed sheet.
        pub fn owner_node(&self) -> Option<Node> {
            let raw = self.raw;
            let owner = run(move || NativePtr::new(unsafe { margen_cssstyle_sheet_owner_node(raw.get()) }));
            // SAFETY: the function returns an owning node handle, or null.
            (!owner.is_null()).then(|| unsafe { Node::from_raw(owner.get()) })
        }
    }

    /// `document.styleSheets` (or a shadow root's `styleSheets`): the CSS style sheets of the tree, in tree order. Empty
    /// for any other node. Adopted sheets are not in this list ([`adopted_style_sheets`]).
    pub fn style_sheets(document_or_shadow_root: &Node) -> Vec<StyleSheet> {
        let target = node_ptr(document_or_shadow_root);
        run(move || {
            let count = unsafe { margen_cssstyle_sheet_list_length(target.get()) };
            (0..count).filter_map(|index| StyleSheet::adopt(unsafe { margen_cssstyle_sheet_list_item(target.get(), index) })).collect()
        })
    }

    /// `adoptedStyleSheets` of a document or shadow root. Empty for any other node.
    pub fn adopted_style_sheets(document_or_shadow_root: &Node) -> Vec<StyleSheet> {
        let target = node_ptr(document_or_shadow_root);
        run(move || {
            let count = unsafe { margen_cssstyle_adopted_sheet_count(target.get()) };
            (0..count).filter_map(|index| StyleSheet::adopt(unsafe { margen_cssstyle_adopted_sheet(target.get(), index) })).collect()
        })
    }

    /// Sets `adoptedStyleSheets` of a document or shadow root: the sheets follow the tree's own sheets in the cascade, in
    /// this order. Fails with `NotAllowedError` for a sheet that was not constructed ([`StyleSheet::new`]) or was
    /// constructed for another document, and with [`NOT_APPLICABLE`] for a node that is neither.
    pub fn set_adopted_style_sheets(document_or_shadow_root: &Node, sheets: &[StyleSheet]) -> Result<()> {
        let target = node_ptr(document_or_shadow_root);
        let raws: Vec<NativePtr> = sheets.iter().map(|sheet| sheet.raw).collect();
        run(move || {
            let pointers: Vec<*mut margen_cssstyle_sheet> = raws.iter().map(|raw| raw.get()).collect();
            check(unsafe { margen_cssstyle_set_adopted_sheets(target.get(), pointers.as_ptr(), pointers.len()) })
        })
    }

    /// The kind of a [`Rule`] (`CSSRule.type`, and the interface it has).
    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub enum RuleKind {
        /// `CSSStyleRule`: selectors and declarations, perhaps with nested rules.
        Style,
        /// `CSSImportRule`. Nothing is fetched, so its sheet never arrives.
        Import,
        /// `CSSMediaRule`.
        Media,
        /// `CSSFontFaceRule`.
        FontFace,
        /// `CSSPageRule`.
        Page,
        /// `CSSKeyframesRule`.
        Keyframes,
        /// `CSSKeyframeRule`, inside `@keyframes`.
        Keyframe,
        /// `CSSMarginRule`, inside `@page`.
        Margin,
        /// `CSSNamespaceRule`.
        Namespace,
        /// `CSSCounterStyleRule`.
        CounterStyle,
        /// `CSSSupportsRule`.
        Supports,
        /// `CSSFontFeatureValuesRule`.
        FontFeatureValues,
        /// `CSSViewTransitionRule`.
        ViewTransition,
        /// `CSSLayerBlockRule`: `@layer name { ... }`.
        LayerBlock,
        /// `CSSLayerStatementRule`: `@layer a, b;`.
        LayerStatement,
        /// `CSSContainerRule`.
        Container,
        /// `CSSFontPaletteValuesRule`.
        FontPaletteValues,
        /// `CSSPropertyRule`: `@property`.
        Property,
        /// `CSSScopeRule`.
        Scope,
        /// `CSSStartingStyleRule`.
        StartingStyle,
        /// `CSSNestedDeclarations`: declarations after nested rules.
        NestedDeclarations,
        /// `CSSPositionTryRule`.
        PositionTry,
        /// `CSSFunctionRule`.
        Function,
        /// A kind this crate does not name, with WebKit's number for it.
        Other(u32),
    }

    impl RuleKind {
        fn from_raw(kind: c_uint) -> RuleKind {
            // WebKit's StyleRuleType numbers (see margen/cssstyle.h).
            match kind {
                1 => RuleKind::Style,
                3 => RuleKind::Import,
                4 => RuleKind::Media,
                5 => RuleKind::FontFace,
                6 => RuleKind::Page,
                7 => RuleKind::Keyframes,
                8 => RuleKind::Keyframe,
                9 => RuleKind::Margin,
                10 => RuleKind::Namespace,
                11 => RuleKind::CounterStyle,
                12 => RuleKind::Supports,
                14 => RuleKind::FontFeatureValues,
                15 => RuleKind::ViewTransition,
                16 => RuleKind::LayerBlock,
                17 => RuleKind::LayerStatement,
                18 => RuleKind::Container,
                19 => RuleKind::FontPaletteValues,
                21 => RuleKind::Property,
                23 => RuleKind::Scope,
                24 => RuleKind::StartingStyle,
                25 => RuleKind::NestedDeclarations,
                26 => RuleKind::PositionTry,
                27 => RuleKind::Function,
                other => RuleKind::Other(other),
            }
        }
    }

    impl Rule {
        /// What kind of rule this is.
        pub fn kind(&self) -> RuleKind {
            let raw = self.raw;
            RuleKind::from_raw(run(move || unsafe { margen_cssstyle_rule_kind(raw.get()) }))
        }

        /// `cssText`: the rule, serialized.
        pub fn css_text(&self) -> String {
            let raw = self.raw;
            run(move || text(|len| unsafe { margen_cssstyle_rule_css_text(raw.get(), len) }))
        }

        /// `parentStyleSheet`, `None` once the rule was removed.
        pub fn parent_style_sheet(&self) -> Option<StyleSheet> {
            let raw = self.raw;
            run(move || StyleSheet::adopt(unsafe { margen_cssstyle_rule_parent_sheet(raw.get()) }))
        }

        /// `selectorText` of a style or `@page` rule; `None` for other kinds.
        pub fn selector_text(&self) -> Option<String> {
            let raw = self.raw;
            run(move || nullable(|len| unsafe { margen_cssstyle_rule_selector_text(raw.get(), len) }))
        }

        /// Sets `selectorText`. A selector that does not parse is ignored, as on the web.
        pub fn set_selector_text(&self, selector: &str) -> Result<()> {
            let raw = self.raw;
            run(move || check(unsafe { margen_cssstyle_rule_set_selector_text(raw.get(), selector.as_ptr() as *const c_char, selector.len()) }))
        }

        /// `style`: the declarations of a style, `@font-face`, `@page` or keyframe rule, or of nested declarations;
        /// `None` for other kinds. Edits to them change the rule for every element it matches.
        pub fn style(&self) -> Option<StyleDeclaration> {
            let raw = self.raw;
            run(move || StyleDeclaration::adopt(unsafe { margen_cssstyle_rule_style(raw.get()) }))
        }

        /// `cssRules` of a rule that holds rules (`@media`, `@supports`, `@container`, `@layer`, `@scope`,
        /// `@starting-style`, a style rule with nested rules, `@keyframes`); empty for other kinds.
        pub fn rules(&self) -> Vec<Rule> {
            let raw = self.raw;
            run(move || {
                let mut count: c_uint = 0;
                if unsafe { margen_cssstyle_rule_child_count(raw.get(), &mut count) } != 0 {
                    return Vec::new();
                }
                (0..count).filter_map(|index| Rule::adopt(unsafe { margen_cssstyle_rule_child(raw.get(), index) })).collect()
            })
        }

        /// `insertRule(rule, index)` of a grouping rule (or a style rule, for a nested rule). Returns the index it took.
        pub fn insert_rule(&self, rule: &str, index: u32) -> Result<u32> {
            let raw = self.raw;
            run(move || {
                let mut inserted: c_uint = 0;
                check(unsafe { margen_cssstyle_rule_insert_rule(raw.get(), rule.as_ptr() as *const c_char, rule.len(), index, &mut inserted) })
                    .map(|()| inserted)
            })
        }

        /// `deleteRule(index)` of a grouping rule (or a style rule).
        pub fn delete_rule(&self, index: u32) -> Result<()> {
            let raw = self.raw;
            run(move || check(unsafe { margen_cssstyle_rule_delete_rule(raw.get(), index) }))
        }

        /// `conditionText` of `@media`, `@supports` and `@container` rules; `None` for other kinds.
        pub fn condition_text(&self) -> Option<String> {
            let raw = self.raw;
            run(move || nullable(|len| unsafe { margen_cssstyle_rule_condition_text(raw.get(), len) }))
        }

        /// The name of a named rule: an `@layer` block's `name` (empty for an anonymous layer), an `@layer` statement's
        /// `nameList` joined with `", "`, the `name` of `@property`, `@keyframes`, `@counter-style` and
        /// `@font-palette-values`, `@container`'s `containerName`, a keyframe's `keyText`. `None` for other kinds.
        pub fn name(&self) -> Option<String> {
            let raw = self.raw;
            run(move || nullable(|len| unsafe { margen_cssstyle_rule_name(raw.get(), len) }))
        }

        /// The descriptors of an `@property` rule, or `None` for other kinds.
        pub fn property_definition(&self) -> Option<PropertyDefinition> {
            let raw = self.raw;
            run(move || {
                let mut inherits = false;
                if unsafe { margen_cssstyle_property_rule_inherits(raw.get(), &mut inherits) } != 0 {
                    return None;
                }
                Some(PropertyDefinition {
                    name: nullable(|len| unsafe { margen_cssstyle_rule_name(raw.get(), len) }).unwrap_or_default(),
                    syntax: text(|len| unsafe { margen_cssstyle_property_rule_syntax(raw.get(), len) }),
                    inherits,
                    initial_value: nullable(|len| unsafe { margen_cssstyle_property_rule_initial_value(raw.get(), len) }),
                })
            })
        }
    }

    /// `element.style`: the declarations of the element's `style` attribute. Edits are written back to the attribute.
    /// A node that is not an element (a text node, a document) has no `style`: its block reads as empty and every change
    /// fails with [`NOT_APPLICABLE`].
    pub fn inline_style(element: &Node) -> StyleDeclaration {
        let target = node_ptr(element);
        run(move || StyleDeclaration { raw: NativePtr::new(unsafe { margen_cssstyle_inline_style(target.get()) }) })
    }

    /// `getComputedStyle(element, pseudo_element)` (`window.get_computed_style`): the element's computed style, a
    /// read-only block that stays up to date, read again each time it is asked. `pseudo_element` is `""` for the element
    /// itself or a pseudo-element (`"::before"`, `"::after"`, `"::marker"`, `"::first-line"`, `"::placeholder"`...); one
    /// that does not apply gives an empty block, as on the web.
    ///
    /// The values are computed values, as for an element without a box: `width: 50%` stays `50%`.
    pub fn get_computed_style(element: &Node, pseudo_element: &str) -> core::result::Result<StyleDeclaration, StyleError> {
        let target = node_ptr(element);
        run(move || {
            StyleDeclaration::adopt(unsafe { margen_cssstyle_computed_style(target.get(), pseudo_element.as_ptr() as *const c_char, pseudo_element.len()) })
        })
        .ok_or(StyleError::NotStyled)
    }

    impl StyleDeclaration {
        /// `cssText`: the declarations, serialized (empty for a computed style, as in WebKit).
        pub fn css_text(&self) -> String {
            let raw = self.raw;
            run(move || text(|len| unsafe { margen_cssstyle_declaration_css_text(raw.get(), len) }))
        }

        /// Sets `cssText`: the declarations of `text` replace the block's. `NoModificationAllowedError` on a computed style.
        pub fn set_css_text(&self, css_text: &str) -> Result<()> {
            let raw = self.raw;
            run(move || check(unsafe { margen_cssstyle_declaration_set_css_text(raw.get(), css_text.as_ptr() as *const c_char, css_text.len()) }))
        }

        /// `length`: the longhands set in the block, or, for a computed style, every property it has a value for.
        pub fn len(&self) -> u32 {
            let raw = self.raw;
            run(move || unsafe { margen_cssstyle_declaration_length(raw.get()) })
        }

        /// Whether `len()` is 0.
        pub fn is_empty(&self) -> bool {
            self.len() == 0
        }

        /// `item(index)`: the name of a property of the block, `None` past the end.
        pub fn item(&self, index: u32) -> Option<String> {
            let raw = self.raw;
            run(move || nullable(|len| unsafe { margen_cssstyle_declaration_item(raw.get(), index, len) }))
        }

        /// `getPropertyValue(name)`: the value as written (or computed), empty when there is none. Shorthands and custom
        /// properties (`--name`) are named as on the web. Fails with [`NOT_APPLICABLE`] only on the `style` of a node
        /// that is not an element ([`inline_style`]).
        pub fn property(&self, name: &str) -> Result<String> {
            let raw = self.raw;
            if raw.get::<c_void>().is_null() {
                return Err(NOT_APPLICABLE);
            }
            run(move || Ok(text(|len| unsafe { margen_cssstyle_declaration_property_value(raw.get(), name.as_ptr() as *const c_char, name.len(), len) })))
        }

        /// `getPropertyPriority(name)`: `"important"` or empty.
        pub fn property_priority(&self, name: &str) -> String {
            let raw = self.raw;
            run(move || text(|len| unsafe { margen_cssstyle_declaration_property_priority(raw.get(), name.as_ptr() as *const c_char, name.len(), len) }))
        }

        /// `setProperty(name, value)`. A value that does not parse for the property is ignored, as on the web.
        pub fn set_property(&self, name: &str, value: &str) -> Result<()> {
            self.set_property_with_priority(name, value, "")
        }

        /// `setProperty(name, value, priority)`; `priority` is `"important"` or empty.
        pub fn set_property_with_priority(&self, name: &str, value: &str, priority: &str) -> Result<()> {
            let raw = self.raw;
            run(move || {
                check(unsafe {
                    margen_cssstyle_declaration_set_property(
                        raw.get(),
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

        /// `removeProperty(name)`: returns the value it had (empty when there was none).
        pub fn remove_property(&self, name: &str) -> Result<String> {
            let raw = self.raw;
            run(move || {
                let (mut removed, mut len) = (core::ptr::null_mut(), 0usize);
                check(unsafe { margen_cssstyle_declaration_remove_property(raw.get(), name.as_ptr() as *const c_char, name.len(), &mut removed, &mut len) })?;
                Ok(if removed.is_null() { String::new() } else { take(removed, len) })
            })
        }
    }

    /// A typed computed value (`element.computedStyleMap().get(name)`, CSS Typed OM): numbers with their unit and
    /// keywords as themselves, the rest serialized.
    #[derive(Clone, Debug, PartialEq)]
    pub enum TypedValue {
        /// A `CSSKeywordValue`: `block`, `auto`, `none`...
        Keyword(String),
        /// A `CSSUnitValue`: a number in a unit (`"px"`, `"em"`, `"percent"`, `"number"`, `"deg"`, `"s"`...).
        Unit {
            /// The number.
            value: f64,
            /// The unit, as `CSSUnitValue.unit` names it.
            unit: String,
        },
        /// Another `CSSStyleValue` (a colour, a transform, a sum, a list, an unparsed custom property), serialized.
        Other(String),
    }

    /// The typed computed value of `property` for `element` (`element.computedStyleMap().get(property)`), or `None`
    /// when it has none (a custom property that is not set). An unknown property name is a `TypeError`.
    pub fn computed_typed_value(element: &Node, property: &str) -> Result<Option<TypedValue>> {
        let target = node_ptr(element);
        run(move || {
            let mut raw = margen_cssstyle_typed_value { kind: 0, number: 0.0, text: core::ptr::null_mut(), text_length: 0, unit: core::ptr::null_mut(), unit_length: 0 };
            let code = unsafe { margen_cssstyle_computed_typed_value(target.get(), property.as_ptr() as *const c_char, property.len(), &mut raw) };
            let text = (!raw.text.is_null()).then(|| take(raw.text, raw.text_length)).unwrap_or_default();
            let unit = (!raw.unit.is_null()).then(|| take(raw.unit, raw.unit_length)).unwrap_or_default();
            check(code)?;
            Ok(match raw.kind as u32 {
                MARGEN_CSSSTYLE_TYPED_KEYWORD => Some(TypedValue::Keyword(text)),
                MARGEN_CSSSTYLE_TYPED_UNIT => Some(TypedValue::Unit { value: raw.number, unit }),
                MARGEN_CSSSTYLE_TYPED_OTHER => Some(TypedValue::Other(text)),
                _ => None,
            })
        })
    }

    /// `matchMedia(query)` (`window.match_media`) for a document: a [`MediaQueryList`] that answers for the document's
    /// environment ([`set_environment`](crate::set_environment)). `None` when the node is not a document.
    pub fn match_media(document: &Document, query: &str) -> Option<MediaQueryList> {
        let target = node_ptr(&document.node());
        run(move || MediaQueryList::adopt(unsafe { margen_cssstyle_match_media(target.get(), query.as_ptr() as *const c_char, query.len()) }))
    }

    /// A `change` event of a [`MediaQueryList`] (`MediaQueryListEvent`).
    #[derive(Clone, Debug, PartialEq, Eq)]
    pub struct MediaQueryListChange {
        /// The list's media queries, serialized (`media`).
        pub media: String,
        /// The new answer (`matches`).
        pub matches: bool,
    }

    /// A change listener added to a [`MediaQueryList`]; pass it to
    /// [`remove_change_listener`](MediaQueryList::remove_change_listener) to remove it. Dropping it does not remove it.
    pub struct ChangeListener {
        raw: NativePtr,
    }

    impl Drop for ChangeListener {
        fn drop(&mut self) {
            let raw = self.raw;
            run(move || unsafe { margen_cssstyle_listener_release(raw.get()) });
        }
    }

    impl core::fmt::Debug for ChangeListener {
        fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
            write!(f, "ChangeListener({:p})", self.raw.get::<c_void>())
        }
    }

    type ChangeCallback = Box<dyn FnMut(&MediaQueryListChange) + Send>;

    unsafe extern "C" fn call_change(context: *mut c_void, media: *const c_char, media_length: usize, matches: bool) {
        // A panic must not unwind into C++.
        let result = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| {
            let callback = unsafe { &mut *(context as *mut ChangeCallback) };
            let media = unsafe { String::from_utf8_lossy(core::slice::from_raw_parts(media as *const u8, media_length)).into_owned() };
            callback(&MediaQueryListChange { media, matches });
        }));
        if result.is_err() {
            eprintln!("cssstyle: a media query list change listener panicked; aborting");
            std::process::abort();
        }
    }

    unsafe extern "C" fn free_change(context: *mut c_void) {
        drop(unsafe { Box::from_raw(context as *mut ChangeCallback) });
    }

    impl MediaQueryList {
        /// `media`: the media queries, serialized.
        pub fn media(&self) -> String {
            let raw = self.raw;
            run(move || text(|len| unsafe { margen_cssstyle_media_query_list_media(raw.get(), len) }))
        }

        /// `matches`: whether the queries match the document's environment now.
        pub fn matches(&self) -> bool {
            let raw = self.raw;
            run(move || unsafe { margen_cssstyle_media_query_list_matches(raw.get()) })
        }

        /// `addEventListener("change", listener)`: `listener` runs, on the engine thread, each time the answer changes,
        /// which happens when the environment changes ([`set_environment`](crate::set_environment),
        /// [`set_viewport`](crate::set_viewport)). It stays added until it is removed or the last handle to the list
        /// is dropped: no script engine keeps the list alive.
        pub fn add_change_listener(&self, listener: impl FnMut(&MediaQueryListChange) + Send + 'static) -> ChangeListener {
            let raw = self.raw;
            let context = NativePtr::new(Box::into_raw(Box::new(Box::new(listener) as ChangeCallback)));
            let added = run(move || {
                NativePtr::new(unsafe { margen_cssstyle_media_query_list_add_change_listener(raw.get(), Some(call_change), Some(free_change), context.get()) })
            });
            ChangeListener { raw: added }
        }

        /// `removeEventListener("change", listener)`.
        pub fn remove_change_listener(&self, listener: &ChangeListener) {
            let (raw, added) = (self.raw, listener.raw);
            run(move || unsafe { margen_cssstyle_media_query_list_remove_change_listener(raw.get(), added.get()) })
        }
    }

    /// A custom property definition: what `CSS.registerProperty()` takes and an `@property` rule holds.
    #[derive(Clone, Debug, PartialEq, Eq)]
    pub struct PropertyDefinition {
        /// The name, with its `--`.
        pub name: String,
        /// The syntax (`"<length>"`, `"<color> | none"`, `"*"`...).
        pub syntax: String,
        /// Whether the property inherits.
        pub inherits: bool,
        /// The initial value; required unless the syntax is `"*"`.
        pub initial_value: Option<String>,
    }

    /// The `CSS` namespace of the web, for a document.
    pub mod css {
        use super::*;

        /// `CSS.supports(property, value)`: whether the engine parses `value` for `property`.
        pub fn supports(document: &Document, property: &str, value: &str) -> bool {
            let target = node_ptr(&document.node());
            run(move || unsafe {
                margen_cssstyle_supports(target.get(), property.as_ptr() as *const c_char, property.len(), value.as_ptr() as *const c_char, value.len())
            })
        }

        /// `CSS.supports(condition)`: the condition of an `@supports` rule (`"(display: grid) and (not (color: nonsense))"`,
        /// `"selector(:has(a))"`).
        pub fn supports_condition(document: &Document, condition: &str) -> bool {
            let target = node_ptr(&document.node());
            run(move || unsafe { margen_cssstyle_supports_condition(target.get(), condition.as_ptr() as *const c_char, condition.len()) })
        }

        /// `CSS.escape(ident)`: `ident` escaped for use as a CSS identifier.
        pub fn escape(ident: &str) -> String {
            run(move || text(|len| unsafe { margen_cssstyle_escape(ident.as_ptr() as *const c_char, ident.len(), len) }))
        }

        /// `CSS.registerProperty(definition)`: registers a custom property for the document, as an `@property` rule does,
        /// so it has a syntax, an initial value and a fixed inheritance. Fails with `SyntaxError` for an invalid name,
        /// syntax or initial value, and `InvalidModificationError` (13) for a name already registered.
        pub fn register_property(document: &Document, definition: &PropertyDefinition) -> Result<()> {
            let target = node_ptr(&document.node());
            run(move || {
                let initial = definition.initial_value.as_deref().unwrap_or("");
                check(unsafe {
                    margen_cssstyle_register_property(
                        target.get(),
                        definition.name.as_ptr() as *const c_char,
                        definition.name.len(),
                        definition.syntax.as_ptr() as *const c_char,
                        definition.syntax.len(),
                        definition.inherits,
                        definition.initial_value.is_some(),
                        initial.as_ptr() as *const c_char,
                        initial.len(),
                    )
                })
            })
        }
    }
}
