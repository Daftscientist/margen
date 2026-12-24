//! WebKit's layout: the position and size of every box and every line of text of a [`domtree`] document styled by [`cssstyle`],
//! in a viewport the caller gives.
//!
//! There are two ways to lay out a document:
//!
//! - [`TreeLayout`] builds the document's render tree and lays it out with the layout code of WebKit's renderers, as a browser
//!   does: block and inline layout, flexbox, grid, tables, columns, positioned and replaced elements, form controls, lists,
//!   generated content and SVG. It can be brought up to date after the document changes.
//! - [`layout`] lays out simpler documents without building a render tree (see below).
//!
//! Both give the same geometry through [`Layout`].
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
//! [`TreeLayout`] lays out everything the render tree has. Four things need another part of the engine while layout runs, and are
//! reported as [`LayoutError::Unsupported`] with the element: anchor positioning, `container-type: size` and `inline-size`,
//! `content-visibility: auto`, and a floating box whose `shape-outside` is an image. No images are loaded, and the viewport has
//! no scrollbars.
//!
//! [`layout`] builds the layout boxes straight from the DOM and the computed style of its elements, following the
//! render tree's rules for the boxes it supports, and runs the layout formatting contexts on them from the initial
//! containing block (the viewport). Supported: block containers (`block`, `flow-root`, `list-item` without its
//! marker), inline boxes, `inline-block`, line breaks, text, floats, relative, absolute and fixed positioning, tables
//! (without captions), `<canvas>`, `<iframe>`, `<img>` with both sizes given, `display: none` and `display: contents`.
//! A document that needs anything else (flex, grid, multi-column, ruby, table captions and inline tables, other
//! replaced elements and form controls, sticky positioning, `content-visibility`, shadow trees, a block inside an
//! inline box) is reported as [`LayoutError::Unsupported`] instead of being laid out wrongly.
//!
//! [`Layout::client_rects`] and [`Layout::element_metrics`] give the geometry elements report to script (CSSOM View).
//!
//! Every function runs on the [engine thread](margen_wtf::engine), after the [`cssstyle::STYLE_LAYER`].

#![no_std]

extern crate alloc;

use alloc::{string::String, vec::Vec};
use domtree::{Document, Node};
use margen_wtf::engine::NativePtr;
use core::ffi::{c_char, c_int};

mod tree;

pub use tree::TreeLayout;

// The native code calls the DOM, the style layer, the SVG classes, the CSS model, resources and the font backend; name
// the crates so their static libraries are part of the link.
extern crate cssparse;
extern crate rendertree;
extern crate resload;
extern crate svgdom;
extern crate fontcore;

type RawFragment = margen_boxlayout_fragment;

/// The crate's C functions, generated from `include/margen/boxlayout.h` (see `margen_build::Ffi`). The safe API is
/// built on them; they are public for the crates above, whose generated declarations name the types they share.
#[doc(hidden)]
#[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code)]
pub mod sys {
    include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
}
use sys::*;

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
    /// The document has a render tree already. [`TreeLayout`] builds the tree it lays out, because renderers find the layout
    /// code when they are created.
    HasRenderTree,
    /// The document needs something that this layout cannot do; the text names the element and what it needs.
    Unsupported(String),
}

impl core::fmt::Display for LayoutError {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        match self {
            LayoutError::NoViewport => write!(f, "the document has no viewport"),
            LayoutError::HasRenderTree => write!(f, "the document has a render tree already"),
            LayoutError::Unsupported(what) => write!(f, "not supported yet: {what}"),
        }
    }
}

impl core::error::Error for LayoutError {}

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

/// The geometry an element reports to script ([CSSOM View](https://drafts.csswg.org/cssom-view/#extension-to-the-element-interface)),
/// as the engine computes it: what `Element.getBoundingClientRect()`, `offsetParent`, `offsetTop`, `clientWidth`,
/// `scrollHeight` and the like return. Nothing in this layout is scrolled or transformed, so viewport coordinates are
/// those of the initial containing block, the scroll positions are 0 and transforms are not applied; scrollbars take no
/// space.
#[derive(Debug)]
pub struct ElementMetrics {
    /// `getBoundingClientRect()`: the smallest rectangle around the client rects that have an area.
    pub bounding_client_rect: Rect,
    /// `offsetParent`: the nearest positioned ancestor, `<body>`, or for a static element a `<td>`, `<th>` or `<table>`.
    pub offset_parent: Option<Node>,
    /// `offsetLeft` and `offsetTop`: from the offset parent's padding edge (its border edge for `<body>` and tables, and
    /// the root element's for a static `<body>`).
    pub offset_left: i32,
    pub offset_top: i32,
    /// `offsetWidth` and `offsetHeight`: the size of the bounding rectangle.
    pub offset_width: i32,
    pub offset_height: i32,
    /// `clientLeft` and `clientTop`: the widths of the left and top borders.
    pub client_left: i32,
    pub client_top: i32,
    /// `clientWidth` and `clientHeight`: the size of the padding box (the viewport's for the root element, or for `<body>`
    /// in quirks mode). 0 for an inline box.
    pub client_width: i32,
    pub client_height: i32,
    /// `scrollWidth` and `scrollHeight`: the padding box together with the border boxes and text of the descendants it
    /// contains, from its top left corner (the document's size, at least the viewport, for the root element).
    pub scroll_width: i32,
    pub scroll_height: i32,
    /// `scrollLeft` and `scrollTop`: always 0, as nothing is scrolled.
    pub scroll_left: i32,
    pub scroll_top: i32,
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
        let (mut status, mut detail, mut detail_len) = (0 as c_int, core::ptr::null_mut::<c_char>(), 0usize);
        let raw = NativePtr::new(unsafe { margen_boxlayout_layout(target.get(), &mut status, &mut detail, &mut detail_len) });
        match status {
            0 => Ok(Layout { raw }),
            2 => Err(LayoutError::NoViewport),
            3 => Err(LayoutError::Unsupported(unsafe { take_string(detail, detail_len) })),
            _ => unreachable!("the node of a document is a document"),
        }
    })
}

/// Takes over a string the native side allocated.
///
/// # Safety
/// `string` must be `length` bytes returned by a `margen_boxlayout_*` function.
unsafe fn take_string(string: *mut c_char, length: usize) -> String {
    let text = String::from_utf8_lossy(unsafe { core::slice::from_raw_parts(string as *const u8, length) }).into_owned();
    unsafe { margen_boxlayout_string_free(string) };
    text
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
            let mut raw = core::ptr::null_mut::<RawFragment>();
            let count = unsafe { margen_boxlayout_fragments(layout.get(), node.get(), &mut raw) };
            if raw.is_null() {
                return Vec::new();
            }
            let fragments = unsafe { core::slice::from_raw_parts(raw, count) }
                .iter()
                .map(|f| Fragment { rect: Rect { x: f.x, y: f.y, width: f.width, height: f.height }, start: f.start, end: f.end, line: f.line })
                .collect();
            unsafe { margen_boxlayout_fragments_free(raw) };
            fragments
        })
    }

    /// The line boxes of an element whose box lays out inline content (a block container with inline-level children).
    /// Empty for any other element.
    pub fn lines(&self, element: &Node) -> Vec<Rect> {
        let (layout, node) = (self.raw, NativePtr::new(element.as_ptr()));
        run(move || {
            let mut raw = core::ptr::null_mut::<f32>();
            let count = unsafe { margen_boxlayout_lines(layout.get(), node.get(), &mut raw) };
            if raw.is_null() {
                return Vec::new();
            }
            let lines = unsafe { core::slice::from_raw_parts(raw, count * 4) }
                .chunks_exact(4)
                .map(|v| Rect { x: v[0], y: v[1], width: v[2], height: v[3] })
                .collect();
            unsafe { margen_boxlayout_lines_free(raw) };
            lines
        })
    }
}

impl Layout {
    /// `Element.getClientRects()`: the border box of each piece of the element's box (one per line for an inline box,
    /// otherwise one). Empty when the node is not an element or makes no box.
    pub fn client_rects(&self, element: &Node) -> Vec<Rect> {
        let (layout, node) = (self.raw, NativePtr::new(element.as_ptr()));
        run(move || {
            let mut raw = core::ptr::null_mut::<f32>();
            let count = unsafe { margen_boxlayout_client_rects(layout.get(), node.get(), &mut raw) };
            if raw.is_null() {
                return Vec::new();
            }
            let rects = unsafe { core::slice::from_raw_parts(raw, count * 4) }
                .chunks_exact(4)
                .map(|v| Rect { x: v[0], y: v[1], width: v[2], height: v[3] })
                .collect();
            unsafe { margen_boxlayout_rects_free(raw) };
            rects
        })
    }

    /// The geometry `element` reports to script (see [`ElementMetrics`]), or `None` when the node is not an element. An
    /// element that makes no box reports zeros and no offset parent.
    pub fn element_metrics(&self, element: &Node) -> Option<ElementMetrics> {
        let (layout, node) = (self.raw, NativePtr::new(element.as_ptr()));
        // The metrics cross back from the engine thread as plain values; the offset parent as the pointer it hands over.
        let (bounds, sizes, offset_parent) = run(move || {
            let mut raw = core::mem::MaybeUninit::<margen_boxlayout_metrics>::zeroed();
            if unsafe { margen_boxlayout_element_metrics(layout.get(), node.get(), raw.as_mut_ptr()) } == 0 {
                return None;
            }
            let m = unsafe { raw.assume_init() };
            let bounds = Rect { x: m.bounding_x, y: m.bounding_y, width: m.bounding_width, height: m.bounding_height };
            let sizes = [
                m.offset_left, m.offset_top, m.offset_width, m.offset_height, m.client_left, m.client_top, m.client_width,
                m.client_height, m.scroll_width, m.scroll_height,
            ];
            Some((bounds, sizes, NativePtr::new(m.offset_parent)))
        })?;
        let [offset_left, offset_top, offset_width, offset_height, client_left, client_top, client_width, client_height, scroll_width, scroll_height] = sizes;
        // SAFETY: the native side hands over one reference to the offset parent.
        let offset_parent = (!offset_parent.is_null()).then(|| unsafe { Node::from_raw(offset_parent.get()) });
        Some(ElementMetrics {
            bounding_client_rect: bounds,
            offset_parent,
            offset_left,
            offset_top,
            offset_width,
            offset_height,
            client_left,
            client_top,
            client_width,
            client_height,
            scroll_width,
            scroll_height,
            scroll_left: 0,
            scroll_top: 0,
        })
    }
}

impl Drop for Layout {
    fn drop(&mut self) {
        let layout = self.raw;
        run(move || unsafe { margen_boxlayout_free(layout.get()) });
    }
}
