//! Scrolling the boxes of a document without a page. There is no mouse, no frame around the document and nobody who moves an animation on,
//! so whatever a page would be told about a scroll goes nowhere, and the box still scrolls.
//!
//! How far a box scrolls follows from its layout, so the trees here are laid out by `boxlayout`, the crate above. It is the only test
//! program of this crate that names it: the others link without a layout engine.

use boxlayout::web::cssom_view::{BoolOrScrollIntoViewOptions, ElementCssomView, ScrollBehavior, ScrollToOptions};
use boxlayout::web::dom::{Document as WebDocument, Element};
use boxlayout::TreeLayout;
use domtree::Document;

/// A laid out document in a viewport of 800 by 600, through its web API.
struct Page {
    web: WebDocument,
    // The tree goes before its document.
    layout: TreeLayout,
    doc: Document,
}

impl Page {
    /// Every character of its text is a 10px square.
    fn new(body: &str) -> Page {
        textshape::install();
        let doc = Document::new("http://example.test/");
        cssstyle::set_viewport(&doc, 800, 600);
        let style = "body { margin: 0; font: 10px/10px Ahem } .hidden { overflow: hidden }";
        markdom::parse_html_document(&doc, &format!("<!DOCTYPE html><style>{style}</style><body>{body}")).unwrap();
        let layout = TreeLayout::build(&doc).unwrap();
        // SAFETY: both handles stand for the same engine object, which `from_borrowed` takes a reference to.
        let web = unsafe { WebDocument::from_borrowed(doc.node().as_ptr().cast()) }.unwrap();
        Page { web, layout, doc }
    }

    fn element(&self, selector: &str) -> Element {
        self.web.query_selector(selector).unwrap().unwrap_or_else(|| panic!("no {selector}"))
    }

    fn scroll_top(&self, selector: &str) -> i32 {
        self.element(selector).scroll_top().unwrap()
    }

    /// The distance of an element's box from the top of the viewport.
    fn top(&self, selector: &str) -> f64 {
        self.element(selector).get_bounding_client_rect().unwrap().top()
    }
}

#[test]
fn a_box_scrolls_as_far_as_its_content_goes() {
    let mut page = Page::new(
        "<div id=box class=hidden style='width: 100px; height: 100px'>
           <div id=long style='width: 250px; height: 300px'></div><div id=end style='height: 100px'></div>
         </div>",
    );
    let scroller = page.element("#box");
    scroller.set_scroll_top(120).unwrap();
    scroller.set_scroll_left(30).unwrap();
    assert_eq!((scroller.scroll_top().unwrap(), scroller.scroll_left().unwrap()), (120, 30));
    assert_eq!(page.top("#end"), 180.0);

    scroller.set_scroll_top(5000).unwrap();
    assert_eq!((page.scroll_top("#box"), page.top("#end")), (300, 0.0));
    scroller.scroll_to(Some(&ScrollToOptions { top: Some(50.0), ..Default::default() })).unwrap();
    assert_eq!((scroller.scroll_top().unwrap(), scroller.scroll_left().unwrap()), (50, 30));

    // The position stays when the document changes, as far as the content still allows it.
    let long = page.doc.node().query_selector("#long").unwrap().unwrap();
    long.set_attribute("style", "width: 250px; height: 200px").unwrap();
    page.layout.update().unwrap();
    assert_eq!((page.scroll_top("#box"), page.top("#end")), (50, 150.0));
    long.set_attribute("style", "width: 250px; height: 20px").unwrap();
    page.layout.update().unwrap();
    assert_eq!((page.scroll_top("#box"), page.top("#end")), (20, 0.0));
}

#[test]
fn a_smooth_scroll_arrives_at_once() {
    let page = Page::new(
        "<div id=box class=hidden style='height: 100px; scroll-behavior: smooth'><div style='height: 400px'></div></div>",
    );
    let scroller = page.element("#box");
    scroller.set_scroll_top(70).unwrap();
    assert_eq!(page.scroll_top("#box"), 70);
    scroller.scroll_to(Some(&ScrollToOptions { behavior: ScrollBehavior::Smooth, top: Some(90.0), left: None })).unwrap();
    assert_eq!(page.scroll_top("#box"), 90);
}

#[test]
fn a_box_with_snap_positions_stops_at_one() {
    let page = Page::new(
        "<style>#box > div { height: 100px; scroll-snap-align: start }</style>
         <div id=box class=hidden style='height: 100px; scroll-snap-type: y mandatory'><div></div><div></div><div></div></div>",
    );
    page.element("#box").set_scroll_top(95).unwrap();
    assert_eq!(page.scroll_top("#box"), 100);
}

#[test]
fn scroll_into_view_scrolls_every_box_around_the_element() {
    let page = Page::new(
        "<div id=outer class=hidden style='height: 100px'>
           <div style='height: 200px'></div>
           <div id=inner class=hidden style='height: 50px'>
             <div style='height: 200px'></div>
             <div id=target class=hidden style='height: 20px'><div style='height: 90px'></div></div>
             <div style='height: 200px'></div>
           </div>
           <div style='height: 300px'></div>
         </div>",
    );
    let target = page.element("#target");
    let positions = || ["#inner", "#outer", "#target"].map(|selector| page.scroll_top(selector));

    target.scroll_into_view(None).unwrap();
    assert_eq!((positions(), page.top("#target")), ([200, 200, 0], 0.0));
    target.scroll_into_view(Some(&BoolOrScrollIntoViewOptions::Bool(false))).unwrap();
    assert_eq!((positions(), page.top("#target")), ([170, 150, 0], 80.0));
    // It shows already, so nothing moves.
    target.scroll_into_view_if_needed(true).unwrap();
    assert_eq!(positions(), [170, 150, 0]);
}

#[test]
fn form_controls_scroll() {
    let page = Page::new(
        "<select id=list size=2><option>0<option>1<option>2<option>3<option>4<option>5<option id=last>6</select>
         <input id=field style='width: 50px; font: 10px/10px Ahem' value='abcdefghijklmnopqrst'>",
    );
    page.element("#last").scroll_into_view(None).unwrap();
    assert!(page.scroll_top("#list") > 0);
    page.element("#list").set_scroll_top(0).unwrap();
    assert_eq!(page.scroll_top("#list"), 0);
    page.element("#field").set_scroll_left(30).unwrap();
    assert_eq!(page.element("#field").scroll_left().unwrap(), 30);
}

/// Every rectangle is given from the start of the document, so the viewport stays there.
#[test]
fn the_viewport_does_not_scroll() {
    let page = Page::new("<div style='height: 2000px'></div><p id=end style='margin: 0; height: 10px'></p>");
    page.element("html").set_scroll_top(100).unwrap();
    page.element("#end").scroll_into_view(None).unwrap();
    assert_eq!((page.scroll_top("html"), page.top("#end")), (0, 2000.0));
}
