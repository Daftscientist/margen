//! The Layout engine of a window: boxlayout, answering the DOM's questions about where elements are.
//!
//! The DOM ([`domtree::geometry`]) decides when a document is laid out and keeps the layout while it is current; this file
//! only connects it to [`boxlayout::layout`]. Which documents are laid out is the window's choice (shim/window.cpp).

use alloc::{boxed::Box, string::String, string::ToString, vec::Vec};

use domtree::geometry::{self, DocumentLayout, ElementGeometry, LayoutEngine, Rect};
use domtree::{Document, Node};

struct BoxLayout;

/// Makes boxlayout the process's layout engine. Called once, on the engine thread.
pub(crate) fn register() {
    static REGISTERED: margen_wtf::engine::Initializer = margen_wtf::engine::Initializer::new("margen: the layout engine", || geometry::register(&BoxLayout));
    REGISTERED.ensure();
}

impl LayoutEngine for BoxLayout {
    fn layout(&self, document: Document) -> Result<Box<dyn DocumentLayout>, String> {
        match boxlayout::layout(&document) {
            Ok(layout) => Ok(Box::new(LaidOut(layout))),
            Err(error) => Err(error.to_string()),
        }
    }
}

struct LaidOut(boxlayout::Layout);

impl DocumentLayout for LaidOut {
    fn geometry(&self, element: &Node) -> ElementGeometry {
        let Some(metrics) = self.0.element_metrics(element) else { return ElementGeometry::default() };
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
        self.0.client_rects(element).into_iter().map(rect).collect()
    }
}

fn rect(r: boxlayout::Rect) -> Rect {
    Rect { x: r.x, y: r.y, width: r.width, height: r.height }
}
