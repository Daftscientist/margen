//! The geometry elements report to script (CSSOM View): client rects, the bounding rectangle, the offset parent and
//! offsets, and the client and scroll sizes, as the engine computes them.

mod common;

use common::{element, laid_out, px, rect};

fn same(a: &domtree::Node, b: &domtree::Node) -> bool {
    a.as_ptr() == b.as_ptr()
}

#[test]
fn a_block_reports_its_border_box() {
    let (doc, layout) = laid_out("<div id=a style='margin: 5px; padding: 3px; border: 2px solid; width: 50px; height: 20px'></div>");
    let a = element(&doc, "#a");
    let rects = layout.client_rects(&a);
    assert_eq!(rects.len(), 1);
    assert_eq!((rects[0].x, rects[0].y, rects[0].width, rects[0].height), (5.0, 5.0, 60.0, 30.0));
    let m = layout.element_metrics(&a).unwrap();
    assert_eq!(m.bounding_client_rect, rects[0]);
    assert_eq!((m.offset_width, m.offset_height), (60, 30));
    assert_eq!((m.client_left, m.client_top, m.client_width, m.client_height), (2, 2, 56, 26));
    assert_eq!((m.scroll_width, m.scroll_height, m.scroll_left, m.scroll_top), (56, 26, 0, 0));
}

#[test]
fn an_inline_box_has_one_client_rect_per_line() {
    let (doc, layout) = laid_out("<div style='width: 50px'><span id=s>aaa bbb</span></div>");
    let s = element(&doc, "#s");
    let rects = layout.client_rects(&s);
    assert_eq!(rects.iter().map(|r| rect(*r)).collect::<Vec<_>>(), vec![(0.0, 0.0, 30.0, 10.0), (0.0, 10.0, 30.0, 10.0)]);
    let m = layout.element_metrics(&s).unwrap();
    assert_eq!((px(m.bounding_client_rect.width), m.bounding_client_rect.height), (30.0, 20.0));
    assert_eq!((m.offset_width, m.offset_height), (30, 20));
    // An inline box has no client or scroll size.
    assert_eq!((m.client_width, m.client_height, m.scroll_width, m.scroll_height), (0, 0, 0, 0));
}

#[test]
fn the_offset_parent_is_the_nearest_positioned_ancestor() {
    let (doc, layout) = laid_out(
        "<div id=p style='position: relative; margin-left: 20px; border: 4px solid; padding: 6px'>\
         <div><div id=c style='margin-top: 3px; height: 5px'></div></div></div>",
    );
    let m = layout.element_metrics(&element(&doc, "#c")).unwrap();
    assert!(same(m.offset_parent.as_ref().unwrap(), &element(&doc, "#p")));
    // From the positioned ancestor's padding edge: its padding, then the child's margin.
    assert_eq!((m.offset_left, m.offset_top), (6, 9));
}

#[test]
fn a_static_body_measures_from_the_root() {
    let (doc, layout) = laid_out_with_body_margin();
    let m = layout.element_metrics(&element(&doc, "#c")).unwrap();
    assert!(same(m.offset_parent.as_ref().unwrap(), &doc.node().query_selector("body").unwrap().unwrap()));
    // The body's margin and border count: the offset is from the root element's border edge.
    assert_eq!((m.offset_left, m.offset_top), (11, 11));
    let body = layout.element_metrics(&doc.node().query_selector("body").unwrap().unwrap()).unwrap();
    assert!(body.offset_parent.is_none());
    // The body element itself has no offset (CSSOM View 7).
    assert_eq!((body.offset_left, body.offset_top), (0, 0));
}

fn laid_out_with_body_margin() -> (domtree::Document, boxlayout::Layout) {
    let doc = common::document("<!DOCTYPE html><body style='margin: 8px; border: 3px solid'><div id=c></div></body>", 800, 600);
    let layout = boxlayout::layout(&doc).unwrap();
    (doc, layout)
}

#[test]
fn table_cells_are_offset_parents_of_static_elements() {
    let (doc, layout) = laid_out(
        "<table style='border-spacing: 0; border: 5px solid'><tr><td id=td style='padding: 4px; border: 0'><div id=c></div></td></tr></table>",
    );
    let c = layout.element_metrics(&element(&doc, "#c")).unwrap();
    assert!(same(c.offset_parent.as_ref().unwrap(), &element(&doc, "#td")));
    assert_eq!((c.offset_left, c.offset_top), (4, 4));
    // The cell's offset parent is the table, measured from its border edge.
    let td = layout.element_metrics(&element(&doc, "#td")).unwrap();
    assert!(same(td.offset_parent.as_ref().unwrap(), &element(&doc, "table")));
    assert_eq!((td.offset_left, td.offset_top), (5, 5));
}

#[test]
fn fixed_boxes_and_the_root_have_no_offset_parent() {
    let (doc, layout) = laid_out("<div id=f style='position: fixed; top: 7px; left: 9px; width: 1px; height: 1px'></div>");
    let f = layout.element_metrics(&element(&doc, "#f")).unwrap();
    assert!(f.offset_parent.is_none());
    assert_eq!((f.offset_left, f.offset_top), (9, 7));
    assert!(layout.element_metrics(&element(&doc, "html")).unwrap().offset_parent.is_none());
}

#[test]
fn the_root_element_reports_the_viewport_and_the_document_size() {
    let (doc, layout) = laid_out("<div style='width: 1000px; height: 2000px'></div>");
    let html = layout.element_metrics(&element(&doc, "html")).unwrap();
    assert_eq!((html.client_width, html.client_height), (800, 600));
    assert_eq!((html.scroll_width, html.scroll_height), (1000, 2000));
}

#[test]
fn the_scroll_size_counts_overflowing_descendants() {
    let (doc, layout) = laid_out(
        "<div id=s style='width: 100px; height: 50px; padding: 5px; border: 1px solid'>\
         <div style='width: 300px; height: 10px'></div><div style='position: absolute; top: 0; left: 0; width: 900px'></div>\
         <div style='overflow: hidden; width: 10px; height: 200px'><div style='width: 5000px'></div></div></div>",
    );
    let m = layout.element_metrics(&element(&doc, "#s")).unwrap();
    // The 300px child from the content edge, the clipped child's border box; not the absolutely positioned box, whose
    // containing block is the viewport, nor what the clipped child hides.
    assert_eq!((m.scroll_width, m.scroll_height), (305, 215));
    assert_eq!((m.client_width, m.client_height), (110, 60));
}

#[test]
fn an_element_without_a_box_reports_zeros() {
    let (doc, layout) = laid_out("<div id=n style='display: none'></div>");
    let n = element(&doc, "#n");
    assert!(layout.client_rects(&n).is_empty());
    let m = layout.element_metrics(&n).unwrap();
    assert!(m.offset_parent.is_none());
    assert_eq!((m.offset_width, m.client_width, m.scroll_width), (0, 0, 0));
    assert!(layout.element_metrics(&doc.node()).is_none());
}
