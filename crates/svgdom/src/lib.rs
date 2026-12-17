//! WebKit's SVG DOM on top of [`domtree`]: the SVG element classes, their attribute parsing and reflection, and length resolution.
//!
//! No SVG renderer, filter, rasteriser or style resolution is linked; where an SVG element asks the render or style layer, the layer
//! registry answers with its null implementation.
//!
//! ```
//! use domtree::Document;
//! let doc = Document::new("http://example.test/");
//! let svg = svgdom::create_svg_element(&doc, "svg").unwrap();
//! svg.set_attribute("viewBox", "0 0 100 50").unwrap();
//! assert_eq!(svgdom::view_box(&svg), Some([0.0, 0.0, 100.0, 50.0]));
//! ```

use domtree::engine::{self, NativePtr};
use domtree::{Document, Node};
use std::os::raw::{c_char, c_int};

extern crate cssparse;
extern crate domtree;
extern crate margen_wtf;

extern "C" {
    fn margen_svg_create_element(node: *mut std::ffi::c_void, name: *const c_char, len: usize) -> *mut std::ffi::c_void;
    fn margen_svg_kind(node: *mut std::ffi::c_void) -> c_int;
    fn margen_svg_view_box(node: *mut std::ffi::c_void, out: *mut f32) -> c_int;
    fn margen_svg_transform(node: *mut std::ffi::c_void, out: *mut f64) -> c_int;
    fn margen_svg_resolve_length(node: *mut std::ffi::c_void, text: *const c_char, len: usize, mode: c_int, out: *mut f32) -> c_int;
    fn margen_svg_normalize_length(text: *const c_char, len: usize, out_len: *mut usize) -> *mut c_char;
    fn free(ptr: *mut std::ffi::c_void);
}

// Every native call runs on domtree's engine thread, where the DOM and its name tables live (see `domtree::engine`).

/// An element in the SVG namespace (`createElementNS`): the SVG class of a known name, a plain `SVGElement` otherwise.
pub fn create_svg_element(document: &Document, name: &str) -> Option<Node> {
    let node = document.node();
    let target = NativePtr::new(node.as_ptr());
    let raw = engine::run(move || NativePtr::new(unsafe { margen_svg_create_element(target.get(), name.as_ptr() as *const c_char, name.len()) }));
    if raw.is_null() {
        None
    } else {
        // SAFETY: the shim returns the new element with one reference for the handle.
        Some(unsafe { Node::from_raw(raw.get()) })
    }
}

/// Whether the node is an SVG element (1), an `<svg>` element (2), or neither (0).
pub fn kind(node: &Node) -> i32 {
    let target = NativePtr::new(node.as_ptr());
    engine::run(move || unsafe { margen_svg_kind(target.get()) })
}

/// The parsed `viewBox` of an `<svg>` element `[x, y, width, height]`, `None` when absent, malformed or negative.
pub fn view_box(svg: &Node) -> Option<[f32; 4]> {
    let target = NativePtr::new(svg.as_ptr());
    engine::run(move || {
        let mut out = [0f32; 4];
        (unsafe { margen_svg_view_box(target.get(), out.as_mut_ptr()) } != 0).then_some(out)
    })
}

/// The matrix `[a, b, c, d, e, f]` of a graphics element's `transform` attribute (identity when unset), `None` for other nodes.
pub fn transform(node: &Node) -> Option<[f64; 6]> {
    let target = NativePtr::new(node.as_ptr());
    engine::run(move || {
        let mut out = [0f64; 6];
        (unsafe { margen_svg_transform(target.get(), out.as_mut_ptr()) } != 0).then_some(out)
    })
}

/// Direction a length resolves along (percentages and `em`-like units depend on it).
#[derive(Clone, Copy)]
pub enum LengthMode {
    Other = 0,
    Width = 1,
    Height = 2,
}

/// Parse an SVG length and resolve it to user units with `context` as the element it is attached to.
pub fn resolve_length(context: &Node, text: &str, mode: LengthMode) -> Option<f32> {
    let target = NativePtr::new(context.as_ptr());
    engine::run(move || {
        let mut out = 0f32;
        (unsafe { margen_svg_resolve_length(target.get(), text.as_ptr() as *const c_char, text.len(), mode as c_int, &mut out) } != 0).then_some(out)
    })
}

/// The canonical text of an SVG length, `None` when it does not parse.
pub fn normalize_length(text: &str) -> Option<String> {
    engine::run(move || {
        let mut len = 0usize;
        let ptr = unsafe { margen_svg_normalize_length(text.as_ptr() as *const c_char, text.len(), &mut len) };
        if ptr.is_null() {
            return None;
        }
        let s = unsafe { String::from_utf8_lossy(std::slice::from_raw_parts(ptr as *const u8, len)).into_owned() };
        unsafe { free(ptr as *mut std::ffi::c_void) };
        Some(s)
    })
}
