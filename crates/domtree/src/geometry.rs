//! The geometry elements report to script (CSSOM View), answered by a layout engine from a crate above.
//!
//! WebKit's DOM asks its render tree where an element is. This crate has none, so without help every size is 0. A crate
//! that can lay a document out (such as `boxlayout`) is connected here: a [`LayoutEngine`] is [registered](register) once
//! for the process, and each document that should have geometry is [turned on](set_layout). From then on
//! `getBoundingClientRect()`, `offsetTop`, `clientWidth` and the other geometry members of an element, in the web API and
//! in [`Node::geometry`], are answered from the engine's layout of the document. The layout is made when it is first asked
//! for and made again when the document or its styles have changed.
//!
//! ```
//! use domtree::geometry::{self, DocumentLayout, ElementGeometry, LayoutEngine, LayoutMode, Rect};
//! use domtree::{Document, Node};
//!
//! /// An engine that makes every element 100 by 20.
//! struct Fixed;
//! struct FixedLayout;
//! impl LayoutEngine for Fixed {
//!     fn layout(&self, _document: Document) -> Result<Box<dyn DocumentLayout>, String> {
//!         Ok(Box::new(FixedLayout))
//!     }
//! }
//! impl DocumentLayout for FixedLayout {
//!     fn geometry(&self, _element: &Node) -> ElementGeometry {
//!         ElementGeometry { offset_width: 100, offset_height: 20, ..Default::default() }
//!     }
//!     fn client_rects(&self, _element: &Node) -> Vec<Rect> {
//!         vec![Rect { x: 0.0, y: 0.0, width: 100.0, height: 20.0 }]
//!     }
//! }
//!
//! geometry::register(&Fixed);
//! let document = Document::new("http://example.test/");
//! geometry::set_layout(&document, LayoutMode::PerCall);
//! let div = document.create_element("div").unwrap();
//! assert_eq!(div.geometry().unwrap().offset_width, 100);
//! ```

use alloc::{boxed::Box, string::String, vec::Vec};
use core::ffi::{c_char, c_void};
use core::mem::{ManuallyDrop, MaybeUninit};

use margen_wtf::engine::NativePtr;

use crate::{opt, run, sys::*, take, Document, Node};

/// A rectangle in CSS pixels, from the top left corner of the viewport.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Rect {
    pub x: f32,
    pub y: f32,
    pub width: f32,
    pub height: f32,
}

/// The values of an element's geometry members. The default, zeros and no offset parent, is what an element without a box
/// has.
#[derive(Debug, Default)]
pub struct ElementGeometry {
    /// `getBoundingClientRect()`.
    pub bounding_client_rect: Rect,
    /// `offsetParent`.
    pub offset_parent: Option<Node>,
    pub offset_left: i32,
    pub offset_top: i32,
    pub offset_width: i32,
    pub offset_height: i32,
    pub client_left: i32,
    pub client_top: i32,
    pub client_width: i32,
    pub client_height: i32,
    pub scroll_left: i32,
    pub scroll_top: i32,
    pub scroll_width: i32,
    pub scroll_height: i32,
}

/// Lays documents out. Called on the [engine thread](margen_wtf::engine) only.
pub trait LayoutEngine: Sync {
    /// Lays `document` out as it is now, or says why it cannot.
    fn layout(&self, document: Document) -> Result<Box<dyn DocumentLayout>, String>;
}

/// A document laid out by a [`LayoutEngine`]: it describes the document as it was then. Used and dropped on the engine
/// thread.
pub trait DocumentLayout {
    /// The geometry of an element; [`ElementGeometry::default`] when it has no box.
    fn geometry(&self, element: &Node) -> ElementGeometry;
    /// `getClientRects()`: the border box of each piece of the element's box, none when it has no box.
    fn client_rects(&self, element: &Node) -> Vec<Rect>;
}

/// Whether and how a document is laid out when its geometry is asked for.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum LayoutMode {
    /// It is not. Asking for geometry fails ([`GeometryError::LayoutOff`]).
    Off,
    /// The layout is kept until the document or its styles change. It holds references to the document and its nodes, so
    /// end this mode when you are done with the document, or the document is never freed.
    Kept,
    /// The document is laid out for each call again: slower, and nothing is kept.
    PerCall,
}

/// Why an element's geometry cannot be read.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum GeometryError {
    /// The node is not an element.
    NotAnElement,
    /// Layout is [off](LayoutMode::Off) for the element's document.
    LayoutOff,
    /// The engine cannot lay the document out; the text says why.
    NotLaidOut(String),
}

impl core::fmt::Display for GeometryError {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        match self {
            GeometryError::NotAnElement => write!(f, "only elements have geometry"),
            GeometryError::LayoutOff => write!(f, "layout is off for the element's document"),
            GeometryError::NotLaidOut(why) => write!(f, "the document cannot be laid out: {why}"),
        }
    }
}

impl core::error::Error for GeometryError {}

/// Makes `engine` the process's layout engine. The first one registered stays; registering another does nothing.
pub fn register(engine: &'static dyn LayoutEngine) {
    // The C side holds one pointer; a trait object is two, so what it points to is the reference itself.
    let context = NativePtr::new(Box::into_raw(Box::new(engine)));
    run(move || {
        let functions = margen_dom_layout_engine {
            context: context.get() as *mut c_void,
            layout: Some(layout),
            element_geometry: Some(element_geometry),
            client_rects: Some(client_rects),
            release: Some(release),
        };
        // SAFETY: the struct is copied, and what `context` points to is never freed.
        unsafe { margen_dom_register_layout_engine(&functions) }
    })
}

/// Says whether `document` is laid out when its geometry is asked for. A document this was never called for is in no
/// window: like an element that is not displayed on the web, each of its elements reports zeros.
pub fn set_layout(document: &Document, mode: LayoutMode) {
    let node = document.node();
    let target = NativePtr::new(node.as_ptr());
    let mode = match mode {
        LayoutMode::Off => MARGEN_DOM_LAYOUT_OFF,
        LayoutMode::Kept => MARGEN_DOM_LAYOUT_KEPT,
        LayoutMode::PerCall => MARGEN_DOM_LAYOUT_PER_CALL,
    };
    // SAFETY: a live document node, on the engine thread.
    run(move || unsafe { margen_dom_set_document_layout(target.get(), mode) })
}

impl Node {
    /// The geometry of an element, as script reads it: through the DOM, which asks the layout engine (see [`geometry`](self)).
    pub fn geometry(&self) -> Result<ElementGeometry, GeometryError> {
        let element = self.ptr();
        run(move || {
            let mut raw = MaybeUninit::<margen_dom_element_geometry>::uninit();
            let (mut detail, mut length) = (core::ptr::null_mut(), 0);
            // SAFETY: a live node and out parameters that outlive the call, which writes `raw` whatever it returns.
            let status = unsafe { margen_dom_geometry(element.get(), raw.as_mut_ptr(), &mut detail, &mut length) };
            match status {
                0 => Ok(from_raw(unsafe { raw.assume_init() })),
                1 => Err(GeometryError::NotAnElement),
                2 => Err(GeometryError::LayoutOff),
                _ => Err(GeometryError::NotLaidOut(take(detail, length))),
            }
        })
    }
}

/// Takes over the reference to the offset parent that `raw` carries.
fn from_raw(raw: margen_dom_element_geometry) -> ElementGeometry {
    ElementGeometry {
        bounding_client_rect: Rect { x: raw.x, y: raw.y, width: raw.width, height: raw.height },
        offset_parent: opt(NativePtr::new(raw.offset_parent)),
        offset_left: raw.offset_left,
        offset_top: raw.offset_top,
        offset_width: raw.offset_width,
        offset_height: raw.offset_height,
        client_left: raw.client_left,
        client_top: raw.client_top,
        client_width: raw.client_width,
        client_height: raw.client_height,
        scroll_left: raw.scroll_left,
        scroll_top: raw.scroll_top,
        scroll_width: raw.scroll_width,
        scroll_height: raw.scroll_height,
    }
}

// The functions the C++ calls (margen_dom_layout_engine in margen/domtree.h). `margen_dom_layout` is the engine's own
// object: here a boxed DocumentLayout, boxed once more because a trait object's pointer does not fit in one C pointer.

type BoxedLayout = Box<dyn DocumentLayout>;

/// A node the C++ lends for a call, as a handle: the handle must not be dropped, since it has no reference of its own.
fn lent(node: *mut margen_dom_node) -> ManuallyDrop<Node> {
    // SAFETY: never released (ManuallyDrop), so the missing reference is never given back.
    ManuallyDrop::new(unsafe { Node::from_raw(node) })
}

unsafe extern "C" fn layout(context: *mut c_void, document: *mut margen_dom_document, error: *mut margen_dom_layout_error) -> *mut margen_dom_layout {
    // SAFETY: `context` is the leaked reference of `register`; the document handle is this function's to release.
    let engine = unsafe { *(context as *const &'static dyn LayoutEngine) };
    match engine.layout(Document { raw: document }) {
        Ok(layout) => Box::into_raw(Box::new(layout)) as *mut margen_dom_layout,
        Err(why) => {
            unsafe { margen_dom_layout_error_set(error, why.as_ptr() as *const c_char, why.len()) };
            core::ptr::null_mut()
        }
    }
}

unsafe extern "C" fn element_geometry(layout: *mut margen_dom_layout, element: *mut margen_dom_node, out: *mut margen_dom_element_geometry) {
    // SAFETY: a layout made by `layout` above and not released yet.
    let layout = unsafe { &*(layout as *const BoxedLayout) };
    let geometry = layout.geometry(&lent(element));
    let raw = margen_dom_element_geometry {
        x: geometry.bounding_client_rect.x,
        y: geometry.bounding_client_rect.y,
        width: geometry.bounding_client_rect.width,
        height: geometry.bounding_client_rect.height,
        // The reader takes over the handle's reference.
        offset_parent: geometry.offset_parent.map_or(core::ptr::null_mut(), |node| ManuallyDrop::new(node).as_ptr()),
        offset_left: geometry.offset_left,
        offset_top: geometry.offset_top,
        offset_width: geometry.offset_width,
        offset_height: geometry.offset_height,
        client_left: geometry.client_left,
        client_top: geometry.client_top,
        client_width: geometry.client_width,
        client_height: geometry.client_height,
        scroll_left: geometry.scroll_left,
        scroll_top: geometry.scroll_top,
        scroll_width: geometry.scroll_width,
        scroll_height: geometry.scroll_height,
    };
    unsafe { out.write(raw) }
}

unsafe extern "C" fn client_rects(layout: *mut margen_dom_layout, element: *mut margen_dom_node, out: *mut margen_dom_client_rects) {
    // SAFETY: as in `element_geometry`.
    let layout = unsafe { &*(layout as *const BoxedLayout) };
    for rect in layout.client_rects(&lent(element)) {
        unsafe { margen_dom_client_rects_append(out, rect.x, rect.y, rect.width, rect.height) }
    }
}

unsafe extern "C" fn release(layout: *mut margen_dom_layout) {
    // SAFETY: made by `layout` above; the C++ releases each layout once.
    drop(unsafe { Box::from_raw(layout as *mut BoxedLayout) })
}
