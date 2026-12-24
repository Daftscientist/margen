//! An element's geometry comes from the layout engine a crate above registers: the DOM asks it, keeps its layout while the
//! document and its styles stay as they are, and frees it.
//!
//! The engine here counts what it is asked instead of laying anything out. The process has one engine, so this is one test.

use std::sync::atomic::{AtomicUsize, Ordering::SeqCst};
use std::sync::Mutex;

use domtree::geometry::{self, DocumentLayout, ElementGeometry, GeometryError, LayoutEngine, LayoutMode, Rect};
use domtree::{Document, Node};

static LAYOUTS: AtomicUsize = AtomicUsize::new(0);
static LIVE: AtomicUsize = AtomicUsize::new(0);
static REFUSAL: Mutex<Option<String>> = Mutex::new(None);

/// Makes each element as wide as its number of attributes, so a layout of an older document gives another answer.
struct CountingEngine;

struct CountingLayout {
    // As a real layout does, it keeps its document alive.
    _document: Document,
}

impl LayoutEngine for CountingEngine {
    fn layout(&self, document: Document) -> Result<Box<dyn DocumentLayout>, String> {
        LAYOUTS.fetch_add(1, SeqCst);
        if let Some(why) = REFUSAL.lock().unwrap().clone() {
            return Err(why);
        }
        LIVE.fetch_add(1, SeqCst);
        Ok(Box::new(CountingLayout { _document: document }))
    }
}

impl DocumentLayout for CountingLayout {
    fn geometry(&self, element: &Node) -> ElementGeometry {
        let width: i32 = element.attribute("data-width").map_or(0, |w| w.parse().unwrap());
        ElementGeometry {
            bounding_client_rect: Rect { x: 1.5, y: 2.5, width: width as f32, height: 4.0 },
            offset_parent: element.parent().filter(|parent| parent.attribute("data-positioned").is_some()),
            offset_left: 1,
            offset_top: 2,
            offset_width: width,
            offset_height: 4,
            client_left: 5,
            client_top: 6,
            client_width: 7,
            client_height: 8,
            scroll_left: 9,
            scroll_top: 10,
            scroll_width: 11,
            scroll_height: 12,
        }
    }

    fn client_rects(&self, _element: &Node) -> Vec<Rect> {
        vec![Rect::default()]
    }
}

impl Drop for CountingLayout {
    fn drop(&mut self) {
        LIVE.fetch_sub(1, SeqCst);
    }
}

/// How many layouts `job` caused.
fn layouts(job: impl FnOnce()) -> usize {
    let before = LAYOUTS.load(SeqCst);
    job();
    LAYOUTS.load(SeqCst) - before
}

#[test]
fn the_dom_asks_the_layout_engine_for_geometry() {
    let document = Document::new("http://example.test/");
    let parent = document.create_element("div").unwrap();
    parent.set_attribute("data-positioned", "").unwrap();
    document.node().append_child(&parent).unwrap();
    let child = document.create_element("p").unwrap();
    child.set_attribute("data-width", "30").unwrap();
    parent.append_child(&child).unwrap();

    // Before anyone says a document is laid out it is in no window, and its elements report zeros.
    let zeros = child.geometry().unwrap();
    assert_eq!((zeros.bounding_client_rect, zeros.offset_width, zeros.scroll_height), (Rect::default(), 0, 0));
    assert!(zeros.offset_parent.is_none());

    // Off is an error, not zeros. A document can be turned on before there is an engine; the error says what is missing.
    geometry::set_layout(&document, LayoutMode::Off);
    assert_eq!(child.geometry().unwrap_err(), GeometryError::LayoutOff);
    geometry::set_layout(&document, LayoutMode::Kept);
    assert!(matches!(child.geometry().unwrap_err(), GeometryError::NotLaidOut(why) if why.contains("no layout engine")));

    // Every value comes from the engine, through Element's own members.
    geometry::register(&CountingEngine);
    let values = child.geometry().unwrap();
    assert_eq!(values.bounding_client_rect, Rect { x: 1.5, y: 2.5, width: 30.0, height: 4.0 });
    assert_eq!(values.offset_parent.unwrap().as_ptr(), parent.as_ptr());
    assert_eq!((values.offset_left, values.offset_top, values.offset_width, values.offset_height), (1, 2, 30, 4));
    assert_eq!((values.client_left, values.client_top, values.client_width, values.client_height), (5, 6, 7, 8));
    assert_eq!((values.scroll_left, values.scroll_top, values.scroll_width, values.scroll_height), (9, 10, 11, 12));
    assert_eq!(document.create_text("x").geometry().unwrap_err(), GeometryError::NotAnElement);

    // The layout is kept while the document stays as it is, and made again after a change.
    assert_eq!(LIVE.load(SeqCst), 1);
    assert_eq!(layouts(|| drop((child.geometry(), parent.geometry(), child.geometry()))), 0, "nothing changed");
    let changes = layouts(|| {
        child.set_attribute("data-width", "50").unwrap();
        assert_eq!(child.geometry().unwrap().offset_width, 50, "an attribute changed");
        child.append_child(&document.create_text("words")).unwrap();
        child.geometry().unwrap();
        child.first_child().unwrap().set_text_content("other words").unwrap();
        child.geometry().unwrap();
    });
    assert_eq!(changes, 3, "one layout for each change");
    assert_eq!(LIVE.load(SeqCst), 1, "an out-of-date layout is freed");

    // A document the engine refuses says why, once per state of the document.
    *REFUSAL.lock().unwrap() = Some("<p> is made of jelly".into());
    child.set_attribute("data-width", "60").unwrap();
    let refused = layouts(|| {
        for _ in 0..2 {
            assert_eq!(child.geometry().unwrap_err(), GeometryError::NotLaidOut("<p> is made of jelly".into()));
        }
    });
    assert_eq!(refused, 1, "asking again does not lay out again");
    *REFUSAL.lock().unwrap() = None;
    child.set_attribute("data-width", "70").unwrap();
    assert_eq!(child.geometry().unwrap().offset_width, 70);

    // Per call: right each time, one layout for a call that reads every value, and nothing is kept.
    geometry::set_layout(&document, LayoutMode::PerCall);
    assert_eq!(LIVE.load(SeqCst), 0);
    assert_eq!(layouts(|| assert_eq!(child.geometry().unwrap().offset_width, 70)), 1);
    assert_eq!(LIVE.load(SeqCst), 0);
}
