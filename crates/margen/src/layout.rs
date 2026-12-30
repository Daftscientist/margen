//! The Layout engine of a window: boxlayout, answering the DOM's questions about where elements are.
//!
//! The document of a window with this engine has a render tree ([`boxlayout::TreeLayout`]) from the moment the window opens until
//! it closes, so that everything that depends on what is displayed (`innerText`, used values of styles, the size of an image) has
//! one answer, whatever was asked before. The boxes are made when something first asks for any of these, and laid out when
//! something asks for geometry. Before each answer the tree and the layout are brought up to date with what changed. A document
//! that outlives its window is laid out for each call.
//!
//! The DOM ([`domtree::geometry`]) asks through [`LayoutEngine`] and turns an error into the error of the member that was
//! called. The window (shim/window.cpp) says when it opens and closes.

use alloc::{boxed::Box, rc::Rc, string::String, string::ToString, vec::Vec};
use core::cell::RefCell;
use core::mem::ManuallyDrop;

use boxlayout::TreeLayout;
use domtree::geometry::{self, DocumentLayout, ElementGeometry, LayoutEngine, Rect};
use domtree::sys::margen_dom_node;
use domtree::{Document, Node};
use margen_wtf::engine::{is_engine_thread, Initializer};

use crate::sys;

struct BoxLayout;

/// Makes boxlayout the process's layout engine and connects it to the windows. Called once, on the engine thread.
pub(crate) fn register() {
    static REGISTERED: Initializer = Initializer::new("margen: the layout engine", || {
        geometry::register(&BoxLayout);
        let window = sys::margen_window_layout { opened: Some(opened), closed: Some(closed) };
        // SAFETY: the struct is copied.
        unsafe { sys::margen_window_set_layout(&window) }
    });
    REGISTERED.ensure();
}

/// A layout, shared by the window that keeps it and the call that reads it.
type SharedLayout = Rc<RefCell<TreeLayout>>;

/// The document of an open window, by address (the window keeps it alive), and its layout.
struct Open {
    document: *mut margen_dom_node,
    layout: SharedLayout,
}

/// The documents of the open windows that have the Layout engine.
struct OpenWindows(RefCell<Vec<Open>>);

// SAFETY: `with_open` lets only the engine thread at it.
unsafe impl Sync for OpenWindows {}

static OPEN: OpenWindows = OpenWindows(RefCell::new(Vec::new()));

/// Runs `job` on the open windows. It must not call the engine, which may call back into this file.
fn with_open<T>(job: impl FnOnce(&mut Vec<Open>) -> T) -> T {
    assert!(is_engine_thread());
    job(&mut OPEN.0.borrow_mut())
}

unsafe extern "C" fn opened(document: *mut margen_dom_node) {
    // SAFETY: a live document node, lent for this call: the handle has no reference of its own, so it is never dropped.
    let node = ManuallyDrop::new(unsafe { Node::from_raw(document) });
    // Building the tree fails without a viewport or with a tree already there. A window's document has the one and not the other;
    // if that ever changes, the document is laid out for each call, and the call gets the error.
    if let Ok(layout) = attach(&Document::of(&node)) {
        with_open(|open| open.push(Open { document, layout }));
    }
}

unsafe extern "C" fn closed(document: *mut margen_dom_node) {
    let gone = with_open(|open| {
        let index = open.iter().position(|window| window.document == document);
        index.map(|index| open.swap_remove(index))
    });
    // Destroys the render tree, unless a call that is still running holds it.
    drop(gone);
}

/// A render tree for `document`, not laid out yet.
fn attach(document: &Document) -> Result<SharedLayout, String> {
    TreeLayout::attach(document).map(|layout| Rc::new(RefCell::new(layout))).map_err(|error| error.to_string())
}

impl LayoutEngine for BoxLayout {
    fn layout(&self, document: Document) -> Result<Box<dyn DocumentLayout>, String> {
        let node = document.node().as_ptr();
        let kept = with_open(|open| open.iter().find(|window| window.document == node).map(|window| window.layout.clone()));
        let layout = kept.map_or_else(|| attach(&document), Ok)?;
        // Only a question asked while the layout is being updated finds it in use.
        let mut current = layout.try_borrow_mut().map_err(|_| "it is being laid out")?;
        current.update().map_err(|error| error.to_string())?;
        drop(current);
        Ok(Box::new(LaidOut(layout)))
    }
}

struct LaidOut(SharedLayout);

impl DocumentLayout for LaidOut {
    fn geometry(&self, element: &Node) -> ElementGeometry {
        let Some(metrics) = self.0.borrow().element_metrics(element) else { return ElementGeometry::default() };
        ElementGeometry {
            bounding_client_rect: rect(metrics.bounding_client_rect),
            offset_parent: metrics.offset_parent,
            offset_left: metrics.offset_left,
            offset_top: metrics.offset_top,
            offset_width: metrics.offset_width,
            offset_height: metrics.offset_height,
            client_left: metrics.client_left,
            client_top: metrics.client_top,
            client_width: metrics.client_width,
            client_height: metrics.client_height,
            scroll_left: metrics.scroll_left,
            scroll_top: metrics.scroll_top,
            scroll_width: metrics.scroll_width,
            scroll_height: metrics.scroll_height,
        }
    }

    fn client_rects(&self, element: &Node) -> Vec<Rect> {
        self.0.borrow().client_rects(element).into_iter().map(rect).collect()
    }
}

fn rect(r: boxlayout::Rect) -> Rect {
    Rect { x: r.x, y: r.y, width: r.width, height: r.height }
}
