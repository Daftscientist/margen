//! WebKit's layout algorithms (the layout formatting contexts: block and inline layout, floats, margin collapsing and
//! line building) laying out a [`domtree`] document styled by [`cssstyle`], in a viewport the caller gives.
//!
//! ```
//! use domtree::Document;
//! let doc = Document::new("http://example.test/");
//! cssstyle::set_viewport(&doc, 800, 600);
//! markdom::parse_html_document(&doc, "<!DOCTYPE html><style>body { margin: 8px } \
//!     #a { height: 50px; margin-bottom: 20px; padding: 5px; border: 2px solid } \
//!     #b { width: 50%; height: 10px; margin-top: 30px }</style><div id=a></div><div id=b></div>").unwrap();
//! let layout = boxlayout::layout(&doc).unwrap();
//! let a = layout.box_geometry(&doc.node().query_selector("#a").unwrap().unwrap()).unwrap();
//! // The body's 8px margin, then the box: 800 - 2 * 8 wide, 50px tall plus padding and borders.
//! assert_eq!((a.border_box.x, a.border_box.y, a.border_box.width, a.border_box.height), (8.0, 8.0, 784.0, 64.0));
//! let b = layout.box_geometry(&doc.node().query_selector("#b").unwrap().unwrap()).unwrap();
//! // The 20px and 30px margins between the boxes collapse into 30px.
//! assert_eq!((b.border_box.y, b.border_box.width), (8.0 + 64.0 + 30.0, 392.0));
//! ```
//!
//! # What is laid out
//!
//! The engine lays out a render tree that the style composer builds from the DOM. Neither is a crate yet, so
//! [`layout`] builds the layout boxes straight from the DOM and the computed style of its elements, following the
//! render tree's rules for the boxes it supports, and runs the layout formatting contexts on them from the initial
//! containing block (the viewport). Supported: block containers (`block`, `flow-root`, `list-item` without its
//! marker), inline boxes, `inline-block`, line breaks, text, floats, relative positioning, `display: none` and
//! `display: contents`. A document that needs anything else (tables, flex, grid, ruby, replaced elements and form
//! controls, fixed or sticky positioning, shadow trees, a block inside an inline box) is reported as
//! [`LayoutError::Unsupported`] instead of being laid out wrongly.
//!
//! Every function runs on the [engine thread](margen_wtf::engine), after the [`cssstyle::STYLE_LAYER`].

use domtree::{Document, Node};
use margen_wtf::engine::NativePtr;
use std::os::raw::{c_char, c_int};

// The native code calls the DOM, the style layer, the SVG classes, the CSS model, resources and the font backend; name
// the crates so their static libraries are part of the link.
extern crate cssparse;
extern crate resload;
extern crate svgdom;
extern crate textshape;

#[repr(C)]
struct RawFragment {
    x: f32,
    y: f32,
    width: f32,
    height: f32,
    start: u32,
    end: u32,
    line: usize,
}

extern "C" {
    fn margen_boxlayout_layout(document: *mut std::ffi::c_void, status: *mut c_int, detail: *mut *mut c_char, detail_len: *mut usize) -> *mut std::ffi::c_void;
    fn margen_boxlayout_free(layout: *mut std::ffi::c_void);
    fn margen_boxlayout_box(layout: *mut std::ffi::c_void, node: *mut std::ffi::c_void, out: *mut f32) -> c_int;
    fn margen_boxlayout_fragments(layout: *mut std::ffi::c_void, node: *mut std::ffi::c_void, out: *mut *mut RawFragment) -> usize;
    fn margen_boxlayout_lines(layout: *mut std::ffi::c_void, node: *mut std::ffi::c_void, out: *mut *mut f32) -> usize;
    fn free(ptr: *mut std::ffi::c_void);
}

/// Runs `job` on the engine thread, after the style layer is registered.
fn run<T: Send>(job: impl FnOnce() -> T + Send) -> T {
    cssstyle::STYLE_LAYER.run(job)
}

/// Why a document could not be laid out.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum LayoutError {
    /// The document has no viewport: give it one with [`cssstyle::set_viewport`]. The viewport is the initial
    /// containing block.
    NoViewport,
    /// The document needs a box that this layout does not build yet; the text names the element and what it needs.
    Unsupported(String),
}

impl std::fmt::Display for LayoutError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            LayoutError::NoViewport => write!(f, "the document has no viewport"),
            LayoutError::Unsupported(what) => write!(f, "not supported yet: {what}"),
        }
    }
}

impl std::error::Error for LayoutError {}

/// A rectangle in CSS pixels, from the top left corner of the viewport.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Rect {
    pub x: f32,
    pub y: f32,
    pub width: f32,
    pub height: f32,
}

impl Rect {
    pub fn right(&self) -> f32 {
        self.x + self.width
    }

    pub fn bottom(&self) -> f32 {
        self.y + self.height
    }
}

/// Widths of the four sides of a box edge (a margin, a border or the padding), in CSS pixels.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Edges {
    pub top: f32,
    pub right: f32,
    pub bottom: f32,
    pub left: f32,
}

/// The used geometry of the box an element generates (CSS 2 box model): the border box, and the margins, borders and
/// padding around and inside it. Margins are the box's own used margins; where they collapse with other margins shows
/// in where the border boxes are.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct BoxGeometry {
    pub border_box: Rect,
    pub margin: Edges,
    pub border: Edges,
    pub padding: Edges,
}

impl BoxGeometry {
    /// The content box: the border box without the borders and the padding.
    pub fn content_box(&self) -> Rect {
        Rect {
            x: self.border_box.x + self.border.left + self.padding.left,
            y: self.border_box.y + self.border.top + self.padding.top,
            width: self.border_box.width - self.border.left - self.border.right - self.padding.left - self.padding.right,
            height: self.border_box.height - self.border.top - self.border.bottom - self.padding.top - self.padding.bottom,
        }
    }

    /// The margin box: the border box with the margins around it.
    pub fn margin_box(&self) -> Rect {
        Rect {
            x: self.border_box.x - self.margin.left,
            y: self.border_box.y - self.margin.top,
            width: self.border_box.width + self.margin.left + self.margin.right,
            height: self.border_box.height + self.margin.top + self.margin.bottom,
        }
    }
}

/// A piece of a text node, or of an inline box, on one line.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Fragment {
    pub rect: Rect,
    /// For text: the offsets (in UTF-16 code units) of the piece's first character and of the one after its last, in the
    /// text node's data. Zero for an inline box.
    pub start: u32,
    pub end: u32,
    /// The index of the line the piece is on, among the lines of its block container.
    pub line: usize,
}

/// The layout of a document: the geometry of the boxes its nodes generate. It describes the document as it was when laid
/// out; after the document or its style changes, lay it out again.
pub struct Layout {
    raw: NativePtr,
}

// SAFETY: the native layout is only touched on the engine thread; the handle itself is a plain pointer.
unsafe impl Send for Layout {}
unsafe impl Sync for Layout {}

/// Lays out `document` in its viewport (see [`cssstyle::set_viewport`]).
pub fn layout(document: &Document) -> Result<Layout, LayoutError> {
    let node = document.node();
    let target = NativePtr::new(node.as_ptr());
    run(move || {
        let (mut status, mut detail, mut detail_len) = (0 as c_int, std::ptr::null_mut::<c_char>(), 0usize);
        let raw = NativePtr::new(unsafe { margen_boxlayout_layout(target.get(), &mut status, &mut detail, &mut detail_len) });
        match status {
            0 => Ok(Layout { raw }),
            2 => Err(LayoutError::NoViewport),
            3 => {
                let text = unsafe { String::from_utf8_lossy(std::slice::from_raw_parts(detail as *const u8, detail_len)).into_owned() };
                unsafe { free(detail as *mut std::ffi::c_void) };
                Err(LayoutError::Unsupported(text))
            }
            _ => unreachable!("the node of a document is a document"),
        }
    })
}

impl Layout {
    /// The geometry of the box `node` generates, or `None` when it generates none (it is not an element, it has
    /// `display: none` or `display: contents`, or it is not in the document that was laid out). For an inline box
    /// (`display: inline`), see [`Layout::fragments`] for where its pieces are on the lines.
    pub fn box_geometry(&self, node: &Node) -> Option<BoxGeometry> {
        let (layout, node) = (self.raw, NativePtr::new(node.as_ptr()));
        run(move || {
            let mut values = [0f32; 16];
            if unsafe { margen_boxlayout_box(layout.get(), node.get(), values.as_mut_ptr()) } == 0 {
                return None;
            }
            let edges = |i: usize| Edges { top: values[i], right: values[i + 1], bottom: values[i + 2], left: values[i + 3] };
            Some(BoxGeometry {
                border_box: Rect { x: values[0], y: values[1], width: values[2], height: values[3] },
                margin: edges(4),
                border: edges(8),
                padding: edges(12),
            })
        })
    }

    /// The pieces of a text node, or of an inline box, on the lines of its block container, in line order. Empty when
    /// the node is not laid out in lines.
    pub fn fragments(&self, node: &Node) -> Vec<Fragment> {
        let (layout, node) = (self.raw, NativePtr::new(node.as_ptr()));
        run(move || {
            let mut raw = std::ptr::null_mut::<RawFragment>();
            let count = unsafe { margen_boxlayout_fragments(layout.get(), node.get(), &mut raw) };
            if raw.is_null() {
                return Vec::new();
            }
            let fragments = unsafe { std::slice::from_raw_parts(raw, count) }
                .iter()
                .map(|f| Fragment { rect: Rect { x: f.x, y: f.y, width: f.width, height: f.height }, start: f.start, end: f.end, line: f.line })
                .collect();
            unsafe { free(raw as *mut std::ffi::c_void) };
            fragments
        })
    }

    /// The line boxes of an element whose box lays out inline content (a block container with inline-level children).
    /// Empty for any other element.
    pub fn lines(&self, element: &Node) -> Vec<Rect> {
        let (layout, node) = (self.raw, NativePtr::new(element.as_ptr()));
        run(move || {
            let mut raw = std::ptr::null_mut::<f32>();
            let count = unsafe { margen_boxlayout_lines(layout.get(), node.get(), &mut raw) };
            if raw.is_null() {
                return Vec::new();
            }
            let lines = unsafe { std::slice::from_raw_parts(raw, count * 4) }
                .chunks_exact(4)
                .map(|v| Rect { x: v[0], y: v[1], width: v[2], height: v[3] })
                .collect();
            unsafe { free(raw as *mut std::ffi::c_void) };
            lines
        })
    }
}

impl Drop for Layout {
    fn drop(&mut self) {
        let layout = self.raw;
        run(move || unsafe { margen_boxlayout_free(layout.get()) });
    }
}
