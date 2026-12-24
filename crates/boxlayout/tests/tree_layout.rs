//! What `TreeLayout` does beyond the pages of `render_trees.rs`: which documents it refuses and how it says so, content that
//! `layout()` cannot lay out, and geometry after the document changes. The style sheet and the font are those of
//! `common::laid_out`, so the expected numbers follow from the style: every character is a 10px square.

mod common;

use boxlayout::{LayoutError, TreeLayout};
use common::{element, laid_out_render_tree, rect};
use domtree::Document;

fn border_box(doc: &Document, layout: &TreeLayout, selector: &str) -> (f32, f32, f32, f32) {
    rect(layout.box_geometry(&element(doc, selector)).unwrap().border_box)
}

fn unsupported(markup: &str) -> String {
    match TreeLayout::build(&common::document(markup, 800, 600)) {
        Err(LayoutError::Unsupported(what)) => what,
        Err(error) => panic!("{markup}: {error}"),
        Ok(_) => panic!("{markup}: laid out"),
    }
}

#[test]
fn what_needs_another_part_of_the_engine_is_an_error_that_names_the_element() {
    for (markup, element, what) in [
        ("<section style='container-type: size'></section>", "<section>", "container-type"),
        ("<section style='container-type: inline-size'></section>", "<section>", "container-type"),
        (
            "<p style='anchor-name: --a'></p><nav style='position: absolute; top: anchor(--a bottom)'></nav>",
            "<nav>",
            "anchor positioning",
        ),
        ("<aside style='float: left; shape-outside: url(x.png)'></aside>", "<aside>", "shape-outside"),
        ("<aside style='float: left; shape-outside: linear-gradient(red, blue)'></aside>", "<aside>", "shape-outside"),
    ] {
        let error = unsupported(markup);
        assert!(error.contains(element) && error.contains(what), "{markup}: {error}");
    }
}

#[test]
fn an_update_can_make_a_document_unsupported_and_supported_again() {
    let (doc, mut layout) = laid_out_render_tree("<div id=a style='height: 10px'></div>");
    let a = element(&doc, "#a");
    a.set_attribute("style", "height: 10px; container-type: size").unwrap();
    assert!(matches!(layout.update(), Err(LayoutError::Unsupported(_))));
    assert!(layout.box_geometry(&a).is_none());
    a.set_attribute("style", "height: 20px").unwrap();
    layout.update().unwrap();
    assert_eq!(border_box(&doc, &layout, "#a"), (0.0, 0.0, 800.0, 20.0));
}

#[test]
fn a_document_has_one_render_tree_at_a_time_and_needs_a_viewport() {
    let (doc, layout) = laid_out_render_tree("<div></div>");
    assert!(matches!(TreeLayout::build(&doc), Err(LayoutError::HasRenderTree)));
    drop(layout);
    TreeLayout::build(&doc).unwrap();

    let without_viewport = Document::new("http://example.test/");
    assert!(matches!(TreeLayout::build(&without_viewport), Err(LayoutError::NoViewport)));
}

#[test]
fn a_shape_outside_that_needs_no_image_wraps_the_lines() {
    let (doc, layout) = laid_out_render_tree(
        "<div style='width: 100px'><div style='float: left; width: 50px; height: 20px; shape-outside: inset(0 20px 0 0)'></div>\
         <span id=s>aa</span></div>",
    );
    // The shape is 30px wide, the box 50px.
    assert_eq!(border_box(&doc, &layout, "#s").0, 30.0);
}

#[test]
fn generated_content_text_transform_and_ruby_take_their_space() {
    let (doc, layout) = laid_out_render_tree(
        "<style>#a::before { content: 'xyz' } #b { text-transform: uppercase }</style>\
         <div><span id=a>a</span></div><div><span id=b>stra\u{DF}e</span></div>\
         <div><ruby id=r>ab<rt id=rt style='font-size: 5px; line-height: 5px'>cdef</rt></ruby></div>",
    );
    let a = layout.fragments(&element(&doc, "#a").first_child().unwrap());
    assert_eq!(rect(a[0].rect), (30.0, 0.0, 10.0, 10.0));
    // The upper case of U+00DF is "SS": seven characters.
    assert_eq!(border_box(&doc, &layout, "#b"), (0.0, 10.0, 70.0, 10.0));
    // The annotation, four characters of 5px, is above the base text of the same width.
    let (base, annotation) = (border_box(&doc, &layout, "#r"), border_box(&doc, &layout, "#rt"));
    assert_eq!((annotation.0, annotation.2), (0.0, 20.0));
    assert_eq!(annotation.1 + annotation.3, base.1);
}

#[test]
fn a_sticky_box_stays_in_the_flow_and_moves_in_from_the_edge_of_the_viewport() {
    let (doc, layout) = laid_out_render_tree(
        "<div style='height: 100px'><div id=s style='position: sticky; top: 15px; height: 10px'></div><div id=after>a</div></div>",
    );
    assert_eq!(border_box(&doc, &layout, "#s"), (0.0, 15.0, 800.0, 10.0));
    assert_eq!(border_box(&doc, &layout, "#after"), (0.0, 10.0, 800.0, 10.0));
}

#[test]
fn right_to_left_and_vertical_text_start_at_their_own_edge() {
    let (doc, layout) = laid_out_render_tree(
        "<div id=r dir=rtl>abc</div><div id=v style='writing-mode: vertical-rl; width: 50px; height: 100px'>abc</div>",
    );
    let r = layout.fragments(&element(&doc, "#r").first_child().unwrap());
    assert_eq!(rect(r[0].rect), (770.0, 0.0, 30.0, 10.0));
    let v = layout.fragments(&element(&doc, "#v").first_child().unwrap());
    assert_eq!(rect(v[0].rect), (40.0, 10.0, 10.0, 30.0));
}

#[test]
fn client_rects_have_transforms_and_boxes_do_not() {
    let (doc, layout) = laid_out_render_tree("<div id=t style='width: 20px; height: 10px; transform: translate(5px, 7px)'></div>");
    let t = element(&doc, "#t");
    assert_eq!(border_box(&doc, &layout, "#t"), (0.0, 0.0, 20.0, 10.0));
    assert_eq!(layout.client_rects(&t).into_iter().map(rect).collect::<Vec<_>>(), [(5.0, 7.0, 20.0, 10.0)]);
    assert_eq!(rect(layout.element_metrics(&t).unwrap().bounding_client_rect), (5.0, 7.0, 20.0, 10.0));
}
