//! Stage 3: block layout of parsed HTML documents with style sheets (CSS 2 sections 8, 9.4.1 and 10): boxes stacking
//! in a block formatting context, margins and their collapsing, padding and borders, and widths.

mod common;

use boxlayout::LayoutError;
use common::{border_box, document, geometry, laid_out};

#[test]
fn block_boxes_stack_from_the_top_of_their_containing_block() {
    let (doc, layout) = laid_out(
        "<style>div { height: 20px }</style><div id=a></div><div id=b></div><div id=c style='height: 5px'></div>",
    );
    assert_eq!(border_box(&doc, &layout, "#a"), (0.0, 0.0, 800.0, 20.0));
    assert_eq!(border_box(&doc, &layout, "#b"), (0.0, 20.0, 800.0, 20.0));
    assert_eq!(border_box(&doc, &layout, "#c"), (0.0, 40.0, 800.0, 5.0));
    // The body and the root element take the height of their content, and the root element is as wide as the viewport.
    assert_eq!(border_box(&doc, &layout, "body"), (0.0, 0.0, 800.0, 45.0));
    assert_eq!(border_box(&doc, &layout, "html"), (0.0, 0.0, 800.0, 45.0));
}

#[test]
fn the_default_body_margin_comes_from_the_user_agent_style_sheet() {
    let doc = document("<!DOCTYPE html><div id=a style='height: 10px'></div>", 400, 300);
    let layout = boxlayout::layout(&doc).unwrap();
    assert_eq!(border_box(&doc, &layout, "#a"), (8.0, 8.0, 384.0, 10.0));
    let body = geometry(&doc, &layout, "body");
    assert_eq!((body.margin.top, body.margin.right, body.margin.bottom, body.margin.left), (8.0, 8.0, 8.0, 8.0));
}

#[test]
fn adjoining_vertical_margins_of_siblings_collapse_to_the_largest() {
    let (doc, layout) = laid_out(
        "<style>div { height: 10px }</style>\
         <div id=a style='margin-bottom: 20px'></div><div id=b style='margin-top: 30px; margin-bottom: 15px'></div>\
         <div id=c style='margin-top: 5px; margin-bottom: 10px'></div><div id=d style='margin-top: -5px'></div>",
    );
    assert_eq!(border_box(&doc, &layout, "#a").1, 0.0);
    // max(20, 30)
    assert_eq!(border_box(&doc, &layout, "#b").1, 40.0);
    // max(15, 5)
    assert_eq!(border_box(&doc, &layout, "#c").1, 65.0);
    // A negative margin collapsing with a positive one: their sum, 10 - 5.
    assert_eq!(border_box(&doc, &layout, "#d").1, 80.0);
    // The used margins of the boxes are their own, whatever collapsed.
    let b = geometry(&doc, &layout, "#b");
    assert_eq!((b.margin.top, b.margin.bottom), (30.0, 15.0));
}

#[test]
fn a_first_child_margin_collapses_through_its_parent_unless_border_or_padding_separates_them() {
    let (doc, layout) = laid_out(
        "<div id=p1><div id=c1 style='margin-top: 20px; height: 10px'></div></div>\
         <div id=p2 style='border-top: 1px solid; margin-top: 5px'><div id=c2 style='margin-top: 20px; height: 10px'></div></div>\
         <div id=p3 style='padding-top: 3px'><div id=c3 style='margin-top: 20px; height: 10px'></div></div>",
    );
    // The child's margin collapses with its parent's (and through the body and the root element): the parent moves down.
    assert_eq!(border_box(&doc, &layout, "#p1"), (0.0, 20.0, 800.0, 10.0));
    assert_eq!(border_box(&doc, &layout, "#c1"), (0.0, 20.0, 800.0, 10.0));
    // A border separates them: the parent's 5px margin, then its border, then the child's 20px margin.
    assert_eq!(border_box(&doc, &layout, "#p2"), (0.0, 35.0, 800.0, 31.0));
    assert_eq!(border_box(&doc, &layout, "#c2").1, 56.0);
    // So does padding.
    assert_eq!(border_box(&doc, &layout, "#p3"), (0.0, 66.0, 800.0, 33.0));
    assert_eq!(border_box(&doc, &layout, "#c3").1, 89.0);
}

#[test]
fn the_margins_of_an_empty_block_collapse_through_it() {
    let (doc, layout) = laid_out(
        "<div id=a style='height: 10px; margin-bottom: 10px'></div>\
         <div id=empty style='margin-top: 25px; margin-bottom: 15px'></div>\
         <div id=b style='height: 10px; margin-top: 5px'></div>",
    );
    // All four margins are adjoining: max(10, 25, 15, 5).
    assert_eq!(border_box(&doc, &layout, "#b").1, 35.0);
    assert_eq!(border_box(&doc, &layout, "#empty").3, 0.0);
}

#[test]
fn a_paragraph_with_text_does_not_collapse_margins_through_itself() {
    let (doc, layout) = laid_out(
        "<style>p { margin: 10px 0 }</style><p id=a>aaa</p><p id=b>bbb</p><p id=empty></p><p id=c>ccc</p>",
    );
    // Each paragraph has one 10px line.
    assert_eq!(border_box(&doc, &layout, "#a"), (0.0, 10.0, 800.0, 10.0));
    assert_eq!(border_box(&doc, &layout, "#b"), (0.0, 30.0, 800.0, 10.0));
    // The empty paragraph's margins collapse through it, with those of its neighbours.
    assert_eq!(border_box(&doc, &layout, "#empty").3, 0.0);
    assert_eq!(border_box(&doc, &layout, "#c"), (0.0, 50.0, 800.0, 10.0));
}

#[test]
fn padding_and_borders_surround_the_content_box() {
    let (doc, layout) = laid_out(
        "<div id=outer style='padding: 5px 10px 15px 20px; border: solid; border-width: 1px 2px 3px 4px'>\
         <div id=inner style='height: 30px'></div></div>",
    );
    let outer = geometry(&doc, &layout, "#outer");
    assert_eq!((outer.border.top, outer.border.right, outer.border.bottom, outer.border.left), (1.0, 2.0, 3.0, 4.0));
    assert_eq!((outer.padding.top, outer.padding.right, outer.padding.bottom, outer.padding.left), (5.0, 10.0, 15.0, 20.0));
    // Height: 1 + 5 + 30 + 15 + 3.
    assert_eq!(border_box(&doc, &layout, "#outer"), (0.0, 0.0, 800.0, 54.0));
    let content = outer.content_box();
    assert_eq!((content.x, content.y, content.width, content.height), (24.0, 6.0, 764.0, 30.0));
    // The child fills the parent's content box.
    assert_eq!(border_box(&doc, &layout, "#inner"), (24.0, 6.0, 764.0, 30.0));
}

#[test]
fn auto_fixed_and_percentage_widths() {
    let (doc, layout) = laid_out(
        "<div id=parent style='width: 400px; padding: 0 10px'>\
         <div id=auto style='margin: 0 15px; padding: 0 5px; border: 0 solid; border-left-width: 2px'></div>\
         <div id=fixed style='width: 100px; padding: 0 5px'></div>\
         <div id=percent style='width: 25%'></div>\
         <div id=borderbox style='width: 50%; padding: 0 10px; border: 5px solid; box-sizing: border-box'></div>\
         <div id=minmax style='width: 90%; max-width: 300px; min-width: 350px'></div>\
         <div id=centered style='width: 200px; margin: 0 auto'></div>\
         <div id=right style='width: 200px; margin-left: auto'></div></div>",
    );
    // Only the border-box child has a height: its top and bottom borders.
    assert_eq!(border_box(&doc, &layout, "#parent"), (0.0, 0.0, 420.0, 10.0));
    // An auto width fills the containing block: 400 - 2 * 15 of margins, as a border box.
    assert_eq!(border_box(&doc, &layout, "#auto"), (25.0, 0.0, 370.0, 0.0));
    assert_eq!(geometry(&doc, &layout, "#auto").content_box().width, 358.0);
    // A fixed width is the content box's, padding goes around it.
    assert_eq!(border_box(&doc, &layout, "#fixed"), (10.0, 0.0, 110.0, 0.0));
    // A percentage of the containing block's content width.
    assert_eq!(border_box(&doc, &layout, "#percent").2, 100.0);
    // box-sizing: border-box makes the width that of the border box.
    assert_eq!(border_box(&doc, &layout, "#borderbox").2, 200.0);
    assert_eq!(geometry(&doc, &layout, "#borderbox").content_box().width, 170.0);
    // min-width wins over max-width.
    assert_eq!(border_box(&doc, &layout, "#minmax").2, 350.0);
    // Auto horizontal margins centre the box, or push it to the right.
    assert_eq!(border_box(&doc, &layout, "#centered").0, 110.0);
    assert_eq!(border_box(&doc, &layout, "#right").0, 210.0);
}

#[test]
fn heights_fixed_percentage_and_constrained() {
    let (doc, layout) = laid_out(
        "<div id=parent style='height: 200px'><div id=half style='height: 50%'></div>\
         <div id=min style='min-height: 30px'></div><div id=max style='height: 100px; max-height: 40px'></div></div>\
         <div id=auto><div id=percent-of-auto style='height: 50%'></div></div>",
    );
    assert_eq!(border_box(&doc, &layout, "#half"), (0.0, 0.0, 800.0, 100.0));
    assert_eq!(border_box(&doc, &layout, "#min"), (0.0, 100.0, 800.0, 30.0));
    assert_eq!(border_box(&doc, &layout, "#max"), (0.0, 130.0, 800.0, 40.0));
    // A percentage of a containing block whose height depends on its content is treated as auto.
    assert_eq!(border_box(&doc, &layout, "#percent-of-auto").3, 0.0);
    assert_eq!(border_box(&doc, &layout, "#auto"), (0.0, 200.0, 800.0, 0.0));
}

#[test]
fn relative_positioning_moves_the_box_without_moving_its_siblings() {
    let (doc, layout) = laid_out(
        "<div id=a style='height: 10px; position: relative; top: 5px; left: 7px'></div><div id=b style='height: 10px'></div>",
    );
    assert_eq!(border_box(&doc, &layout, "#a"), (7.0, 5.0, 800.0, 10.0));
    assert_eq!(border_box(&doc, &layout, "#b"), (0.0, 10.0, 800.0, 10.0));
}

#[test]
fn display_none_and_contents_generate_no_box() {
    let (doc, layout) = laid_out(
        "<div id=none style='display: none; height: 50px'></div>\
         <div id=contents style='display: contents'><div id=child style='height: 10px'></div></div>\
         <div id=after style='height: 10px'></div>",
    );
    assert!(layout.box_geometry(&common::element(&doc, "#none")).is_none());
    assert!(layout.box_geometry(&common::element(&doc, "#contents")).is_none());
    // The children of a display: contents element are laid out in its place.
    assert_eq!(border_box(&doc, &layout, "#child"), (0.0, 0.0, 800.0, 10.0));
    assert_eq!(border_box(&doc, &layout, "#after"), (0.0, 10.0, 800.0, 10.0));
}

#[test]
fn a_document_needs_a_viewport() {
    let doc = domtree::Document::new("http://example.test/");
    markdom::parse_html_document(&doc, "<!DOCTYPE html><div></div>").unwrap();
    assert_eq!(boxlayout::layout(&doc).err(), Some(LayoutError::NoViewport));
}

#[test]
fn boxes_this_layout_does_not_build_yet_are_reported() {
    for (markup, element) in [
        ("<div style='display: flex'></div>", "<div>"),
        ("<div style='display: grid'></div>", "<div>"),
        ("<div style='columns: 2'>x</div>", "<div>"),
        ("<div style='position: sticky'></div>", "<div>"),
        ("<img src=x.png>", "<img>"),
        ("<img src=x.png width=10>", "<img>"),
        ("<video></video>", "<video>"),
        ("<input>", "<input>"),
        ("<span>a<div>block in inline</div></span>", "<div>"),
    ] {
        let doc = document(&format!("<!DOCTYPE html>{markup}"), 800, 600);
        match boxlayout::layout(&doc) {
            Err(LayoutError::Unsupported(text)) => assert!(text.starts_with(element), "{markup}: {text}"),
            other => panic!("{markup}: {:?}", other.map(|_| ())),
        }
    }
}
