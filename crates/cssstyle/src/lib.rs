//! WebKit's style resolution on a [`domtree`] document: selector matching, the cascade, the style builder and computed
//! style, with media queries and viewport units measured against a viewport the caller gives ([`set_viewport`]).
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
//! Every function runs after [`STYLE_LAYER`]. Ensure it (or call [`set_viewport`]) before inserting style sheets into a
//! document: a style sheet inserted while no style layer is registered is not seen later.

use domtree::{Document, Node};
use margen_wtf::engine::{Initializer, NativePtr};
use std::os::raw::{c_char, c_int};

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

/// Gives `document` a viewport of `width` x `height` CSS pixels: what viewport-percentage units (`vw`, `vh`, `vmin`...)
/// and the viewport media features (`width`, `height`, `aspect-ratio`, `orientation`...) measure. Until it has one, a
/// document has no viewport: viewport units compute to zero and media queries with viewport features do not match.
/// Styles computed so far are resolved again on their next read.
pub fn set_viewport(document: &Document, width: u32, height: u32) {
    let node = document.node();
    let target = NativePtr::new(node.as_ptr());
    // Documents of the domtree crate have no host, so the viewport always applies.
    let applied = run(move || unsafe { margen_style_set_viewport(target.get(), width, height) });
    debug_assert_eq!(applied, 1);
}

/// Copies a string the native side allocated and frees it. Runs on the engine thread, inside the job that got it.
fn take(ptr: *mut c_char, len: usize) -> String {
    let s = unsafe { String::from_utf8_lossy(std::slice::from_raw_parts(ptr as *const u8, len)).into_owned() };
    unsafe { margen_style_string_free(ptr) };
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
