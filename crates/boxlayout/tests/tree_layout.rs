//! What `TreeLayout` does beyond the pages of `render_trees.rs`: which documents it refuses and how it says so, content that
//! `layout()` cannot lay out, and geometry after the document changes. The style sheet and the font are those of
//! `common::laid_out`, so the expected numbers follow from the style: every character is a 10px square.

mod common;

use boxlayout::{LayoutError, TreeLayout};
use common::{element, laid_out_render_tree, rect};
use domtree::Document;
use std::time::{Duration, Instant};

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
        ("<main style='content-visibility: auto'><p>a</p></main>", "<main>", "content-visibility: auto"),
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
    a.set_attribute("style", "height: 10px; float: left; shape-outside: linear-gradient(red, blue)").unwrap();
    assert!(matches!(layout.update(), Err(LayoutError::Unsupported(_))));
    assert!(layout.box_geometry(&a).is_none());
    a.set_attribute("style", "height: 20px").unwrap();
    layout.update().unwrap();
    assert_eq!(border_box(&doc, &layout, "#a"), (0.0, 0.0, 800.0, 20.0));
}

#[test]
fn an_update_reports_content_visibility_auto_when_it_comes_and_lays_out_the_content_when_it_goes() {
    let (doc, mut layout) = laid_out_render_tree("<div id=a><div id=b style='height: 100px'></div></div><div id=c>c</div>");
    let a = element(&doc, "#a");
    a.set_attribute("style", "content-visibility: auto").unwrap();
    match layout.update() {
        Err(LayoutError::Unsupported(what)) => assert!(what.contains("<div>") && what.contains("content-visibility: auto"), "{what}"),
        other => panic!("{other:?}"),
    }
    assert!(layout.box_geometry(&a).is_none());
    element(&doc, "#b").set_attribute("style", "height: 60px").unwrap();
    a.remove_attribute("style").unwrap();
    layout.update().unwrap();
    assert_eq!(border_box(&doc, &layout, "#a"), (0.0, 0.0, 800.0, 60.0));
    assert_eq!(border_box(&doc, &layout, "#b"), (0.0, 0.0, 800.0, 60.0));
    assert_eq!(border_box(&doc, &layout, "#c"), (0.0, 60.0, 800.0, 10.0));
}

#[test]
fn content_visibility_auto_does_nothing_to_an_inline_box() {
    let (doc, layout) = laid_out_render_tree("<div><span id=s style='content-visibility: auto'>abc</span></div>");
    assert_eq!(border_box(&doc, &layout, "#s"), (0.0, 0.0, 30.0, 10.0));
}

#[test]
fn hidden_content_takes_no_space_and_has_no_geometry() {
    let (doc, mut layout) = laid_out_render_tree(
        "<div id=a style='content-visibility: hidden'><div id=b style='height: 100px'>text</div></div><div id=c>c</div>",
    );
    let (a, b) = (element(&doc, "#a"), element(&doc, "#b"));
    assert_eq!(border_box(&doc, &layout, "#a"), (0.0, 0.0, 800.0, 0.0));
    assert_eq!(border_box(&doc, &layout, "#c"), (0.0, 0.0, 800.0, 10.0));
    assert!(layout.box_geometry(&b).is_none());
    assert!(layout.client_rects(&b).is_empty());
    assert!(layout.element_metrics(&b).is_none());
    assert!(layout.fragments(&b.first_child().unwrap()).is_empty());

    a.remove_attribute("style").unwrap();
    layout.update().unwrap();
    assert_eq!(border_box(&doc, &layout, "#b"), (0.0, 0.0, 800.0, 100.0));
    assert_eq!(border_box(&doc, &layout, "#c"), (0.0, 100.0, 800.0, 10.0));
}

#[test]
fn the_layout_without_a_render_tree_reports_content_visibility_too() {
    for value in ["auto", "hidden"] {
        let doc = common::document(&format!("<main style='content-visibility: {value}'><p>a</p></main>"), 800, 600);
        match boxlayout::layout(&doc) {
            Err(LayoutError::Unsupported(what)) => assert!(what.contains("<main>") && what.contains("content-visibility"), "{what}"),
            Err(error) => panic!("{value}: {error}"),
            Ok(_) => panic!("{value}: laid out"),
        }
    }
}

#[test]
fn after_a_node_is_removed_there_is_no_geometry_until_the_update() {
    let (doc, mut layout) =
        laid_out_render_tree("<div id=a><span id=s>abc</span> <b id=b>de</b></div><div id=c style='height: 20px'>c</div>");
    let (a, s, b, c) = (element(&doc, "#a"), element(&doc, "#s"), element(&doc, "#b"), element(&doc, "#c"));
    assert_eq!(border_box(&doc, &layout, "#b"), (40.0, 0.0, 20.0, 10.0));
    a.remove_child(&s).unwrap();
    // The removed node, the line it was on, and boxes that had nothing to do with it.
    for node in [&a, &s, &b, &c] {
        assert!(layout.box_geometry(node).is_none());
        assert!(layout.fragments(node).is_empty());
        assert!(layout.lines(node).is_empty());
        assert!(layout.client_rects(node).is_empty());
        assert!(layout.element_metrics(node).is_none());
    }
    assert!(layout.dump().is_empty());

    layout.update().unwrap();
    assert!(layout.box_geometry(&s).is_none());
    assert_eq!(border_box(&doc, &layout, "#b"), (0.0, 0.0, 20.0, 10.0));
    assert_eq!(border_box(&doc, &layout, "#c"), (0.0, 10.0, 800.0, 20.0));

    // A new style is only read by the update, so until then the boxes are where they were.
    c.set_attribute("style", "height: 50px").unwrap();
    assert_eq!(border_box(&doc, &layout, "#c"), (0.0, 10.0, 800.0, 20.0));
    layout.update().unwrap();
    assert_eq!(border_box(&doc, &layout, "#c"), (0.0, 10.0, 800.0, 50.0));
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
fn white_space_at_the_end_of_clamped_content_makes_no_room_for_an_ellipsis() {
    // The second line is "b c" and a tab, 40px. The space behind the tab goes away at the end of the line.
    let (doc, layout) = laid_out_render_tree(
        "<div style='line-clamp: 2; width: 40px; tab-size: 4'>\
         <span>aaaa b c<span id=t style='white-space: pre'>\t</span> </span></div>",
    );
    assert_eq!(border_box(&doc, &layout, "#t"), (30.0, 10.0, 10.0, 10.0));

    // The same lines with a third one behind them. Now the ellipsis is needed, and what stood in its place goes. The box ends
    // after the second line.
    let (doc, layout) = laid_out_render_tree(
        "<div id=c style='line-clamp: 2; width: 40px'>aaaa <span id=w>b</span> <span id=x>c</span> d<br>e</div><div id=after>f</div>",
    );
    assert_eq!(border_box(&doc, &layout, "#c"), (0.0, 0.0, 40.0, 20.0));
    assert_eq!(border_box(&doc, &layout, "#after").1, 20.0);
    assert_eq!(border_box(&doc, &layout, "#w"), (0.0, 10.0, 10.0, 10.0));
}

#[test]
fn a_line_clamp_ends_the_box_after_its_last_line() {
    // Without a clamp the box has four lines.
    for (clamp, height) in [("none", 40.0), ("1", 10.0), ("3", 30.0), ("4", 40.0), ("9", 40.0)] {
        let (doc, layout) =
            laid_out_render_tree(&format!("<div id=c style='line-clamp: {clamp}'>a<br>b<br>c<br>d</div><div id=after>e</div>"));
        assert_eq!(border_box(&doc, &layout, "#c"), (0.0, 0.0, 800.0, height), "line-clamp: {clamp}");
        assert_eq!(border_box(&doc, &layout, "#after").1, height, "line-clamp: {clamp}");
    }
}

#[test]
fn ruby_display_types_lay_out_any_element_as_ruby() {
    let lines = |outer: &str, base: &str, text: &str| {
        let (doc, layout) = laid_out_render_tree(&format!(
            "<{outer} id=r>ab<{text} id=t style='font-size: 5px; line-height: 5px'>cdef</{text}></{outer}>{base}"
        ));
        (border_box(&doc, &layout, "#r"), border_box(&doc, &layout, "#t"))
    };
    let style = "<style>x-ruby { display: ruby } x-text { display: ruby-text }</style>";
    // The same as <ruby> and <rt>: the annotation is over the base, and as wide.
    let (base, annotation) = lines("x-ruby", style, "x-text");
    assert_eq!((base, annotation), lines("ruby", style, "rt"));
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

#[test]
fn an_annotation_goes_over_spaces_in_right_to_left_lines_too() {
    // The annotation is 20px wide in letters of 5px, its base 10px: it stands out by 5px on both sides. Over a space it may go by half a letter.
    let gaps_beside_base = |space: &str| {
        let (doc, layout) = laid_out_render_tree(&format!(
            "<div style='direction: rtl; line-height: 30px'><span id=a>aa</span>{space}<ruby style='ruby-overhang: spaces'>\
             <span id=b>b</span><rt style='font-size: 5px'>cccc</rt></ruby>{space}<span id=c>dd</span></div>",
        ));
        let (a, b, c) = (border_box(&doc, &layout, "#a"), border_box(&doc, &layout, "#b"), border_box(&doc, &layout, "#c"));
        // Latin letters read from left to right in such a line too.
        (b.0 - (a.0 + a.2), c.0 - (b.0 + b.2))
    };
    assert_eq!(gaps_beside_base(" "), (12.5, 12.5));
    assert_eq!(gaps_beside_base(""), (5.0, 5.0));
}

#[test]
fn long_lists_and_large_repeat_counts_for_gap_rules_take_bounded_time() {
    let start = Instant::now();
    let long_list = vec!["1px"; 50_000].join(", ");
    for widths in [long_list.as_str(), "repeat(2147483647, 1px, 2px)", "1px, repeat(auto, 2px), repeat(2147483647, 3px)"] {
        // One item far down makes 50,000 rows with a rule after each. Rules take no space.
        let (doc, layout) = laid_out_render_tree(&format!(
            "<div style='display: grid; grid-auto-rows: 1px; row-gap: 1px; row-rule-style: solid, solid; row-rule-width: {widths}'>\
             <div id=last style='grid-row: 50000'></div></div>",
        ));
        assert_eq!(border_box(&doc, &layout, "#last"), (0.0, 99_998.0, 800.0, 1.0));
    }
    // The time grows with the list and with the number of gaps, not with their product.
    assert!(start.elapsed() < Duration::from_secs(60), "took {:?}", start.elapsed());
}
