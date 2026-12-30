// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Documents that `boxlayout::TreeLayout` laid out. They have a render tree, and still no style composer that brings their styles
//! up to date, so the style change events are this crate's work as in a document without one. The geometry that scroll and view
//! timelines and percentages in a transform need comes from the layout. Nothing scrolls in such a layout, so the program says how far
//! something is scrolled.

mod common;

use animtimeline::web::dom::Document as WebDocument;
use animtimeline::{
    animate, animations, set_box, set_scroll_container, update, AnimateOptions, ElementBox, Keyframe, OnTimeline, ScrollAxis, ScrollContainer,
    Timeline, TimelineTime, Timing,
};
use boxlayout::TreeLayout;
use common::{begin, document, element, value};
use cssstyle::cssom::get_computed_style;
use cssstyle::Environment;
use domtree::Document;

/// A document of `style` and `body`, laid out in a viewport of 800 by 600. Its text is in the Ahem test font: every character is a
/// 10px square.
fn laid_out(style: &str, body: &str) -> (Document, TreeLayout) {
    textshape::install();
    let doc = document(&format!("<!DOCTYPE html><style>body {{ margin: 0; font: 10px/10px Ahem }} {style}</style><body>{body}"));
    let layout = TreeLayout::build(&doc).unwrap();
    (doc, layout)
}

/// Scrolls an element of the layout, or the viewport for `html`, as a program that shows the layout does: the sizes are those the layout
/// reports.
fn scroll_to(doc: &Document, layout: &TreeLayout, selector: &str, scroll_left: f64, scroll_top: f64) {
    let element = element(doc, selector);
    let metrics = layout.element_metrics(&element).unwrap();
    let scroll_container = ScrollContainer {
        scroll_left,
        scroll_top,
        client_width: metrics.client_width.into(),
        client_height: metrics.client_height.into(),
        scroll_width: metrics.scroll_width.into(),
        scroll_height: metrics.scroll_height.into(),
    };
    set_scroll_container(&element, Some(scroll_container));
}

fn width(doc: &Document, layout: &TreeLayout, selector: &str) -> f32 {
    layout.box_geometry(&element(doc, selector)).unwrap().border_box.width
}

fn fade() -> [Keyframe; 2] {
    [Keyframe::new().property("opacity", "0"), Keyframe::new().property("opacity", "1")]
}

/// How far a timeline is, in percent, rounded to two decimals.
fn percent(timeline: &Timeline) -> f64 {
    match timeline.current_time() {
        Some(TimelineTime::Percent(percent)) => (percent * 100.0).round() / 100.0,
        other => panic!("not a percentage: {other:?}"),
    }
}

// Style change events

#[test]
fn a_transition_of_an_element_nobody_read_is_in_the_list() {
    let _test = begin("a_transition_of_an_element_nobody_read_is_in_the_list");
    let (doc, _layout) = laid_out("#a { opacity: 1; transition: opacity 1s linear } #a.off { opacity: 0 }", "<div id=a></div><div id=b></div>");
    update(&doc, 0.0);
    element(&doc, "#a").set_attribute("class", "off").unwrap();
    assert_eq!(animations(&doc).len(), 1);
    update(&doc, 0.0);
    update(&doc, 250.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.75");
}

#[test]
fn reading_one_style_counts_for_the_whole_document() {
    let _test = begin("reading_one_style_counts_for_the_whole_document");
    let (doc, _layout) = laid_out(
        "#a { margin-left: 0px } #a.ready { margin-left: 100px } #a.go { margin-left: 200px; transition: margin-left 1s linear }",
        "<div id=a></div><div id=b></div>",
    );
    update(&doc, 0.0);
    let a = element(&doc, "#a");
    a.set_attribute("class", "ready").unwrap();
    value(&doc, "#b", "color");
    a.set_attribute("class", "go").unwrap();
    update(&doc, 100.0);
    update(&doc, 600.0);
    assert_eq!(value(&doc, "#a", "margin-left"), "150px");
}

#[test]
fn an_element_that_is_put_back_starts_no_transition() {
    let _test = begin("an_element_that_is_put_back_starts_no_transition");
    let (doc, mut layout) = laid_out(
        "#a, #a::before { content: 'x'; opacity: 1; transition: opacity 1s linear } #a.off, #a.off::before { opacity: 0 }",
        "<div id=a></div>",
    );
    update(&doc, 0.0);
    let (a, body) = (element(&doc, "#a"), element(&doc, "body"));
    body.remove_child(&a).unwrap();
    a.set_attribute("class", "off").unwrap();
    body.append_child(&a).unwrap();
    assert!(animations(&doc).is_empty());
    layout.update().unwrap();
    update(&doc, 100.0);
    assert!(animations(&doc).is_empty());
    assert_eq!(value(&doc, "#a", "opacity"), "0");
}

#[test]
fn the_backdrop_of_an_element_that_is_shown_again_is_a_new_one() {
    let _test = begin("the_backdrop_of_an_element_that_is_shown_again_is_a_new_one");
    let style = "#a::backdrop { opacity: 1; transition: opacity 1s linear } #a.off::backdrop { opacity: 0 }";
    let with_layout = laid_out(style, "<div id=a popover=manual>x</div>");
    let without_layout = document(&format!("<!DOCTYPE html><style>{style}</style><div id=a popover=manual>x</div>"));
    for doc in [&with_layout.0, &without_layout] {
        let a = element(doc, "#a");
        // SAFETY: both handles stand for the same engine object, which `from_borrowed` takes a reference to.
        let web = unsafe { WebDocument::from_borrowed(doc.node().as_ptr().cast()) }.unwrap();
        let popover = boxlayout::web::html::HtmlElement::downcast(&web.query_selector("#a").unwrap().unwrap()).unwrap();
        let backdrop = || get_computed_style(&a, "::backdrop").unwrap().property("opacity").unwrap();
        popover.show_popover(None).unwrap();
        update(doc, 0.0);
        a.set_attribute("class", "off").unwrap();
        update(doc, 0.0);
        update(doc, 250.0);
        assert_eq!(backdrop(), "0.75");
        // Hidden, its transition is over. Shown again with another style, it does not start from the style it had.
        popover.hide_popover().unwrap();
        assert!(animations(doc).is_empty());
        a.remove_attribute("class").unwrap();
        popover.show_popover(None).unwrap();
        update(doc, 300.0);
        assert!(animations(doc).is_empty());
        assert_eq!(backdrop(), "1");
    }
}

#[test]
fn the_layout_follows_an_animation() {
    let _test = begin("the_layout_follows_an_animation");
    let (doc, mut layout) = laid_out("@keyframes grow { from { width: 100px } to { width: 200px } } #a { animation: grow 1s linear }", "<div id=a></div>");
    update(&doc, 0.0);
    for (time, expected) in [(250.0, 125.0), (500.0, 150.0), (1500.0, 800.0)] {
        update(&doc, time);
        layout.update().unwrap();
        assert_eq!(width(&doc, &layout, "#a"), expected);
    }
}

#[test]
fn a_layout_can_be_the_first_to_read_a_change() {
    let _test = begin("a_layout_can_be_the_first_to_read_a_change");
    let (doc, mut layout) = laid_out("#a { width: 100px; transition: width 1s linear } #a.wide { width: 200px }", "<div id=a></div>");
    update(&doc, 0.0);
    element(&doc, "#a").set_attribute("class", "wide").unwrap();
    layout.update().unwrap();
    assert_eq!(animations(&doc).len(), 1);
    assert_eq!(width(&doc, &layout, "#a"), 100.0);
    update(&doc, 0.0);
    for (time, expected) in [(500.0, 150.0), (1000.0, 200.0)] {
        update(&doc, time);
        layout.update().unwrap();
        assert_eq!(width(&doc, &layout, "#a"), expected);
    }
}

// Geometry

#[test]
fn geometry_that_is_not_a_number_is_not_taken() {
    let _test = begin("geometry_that_is_not_a_number_is_not_taken");
    let (doc, layout) = laid_out("#box { width: 100px; height: 100px; overflow: hidden } p { margin: 0; height: 300px }", "<div id=box><p id=a></p></div>");
    let (container, subject) = (element(&doc, "#box"), element(&doc, "#a"));
    let timeline = Timeline::scroll(&container, ScrollAxis::Block);
    scroll_to(&doc, &layout, "#box", 0.0, 50.0);
    update(&doc, 0.0);
    assert_eq!(percent(&timeline), 25.0);
    for bad in [f64::NAN, f64::INFINITY, f64::NEG_INFINITY, f64::MAX] {
        set_scroll_container(&container, Some(ScrollContainer { scroll_top: bad, client_height: 100.0, scroll_height: 300.0, ..ScrollContainer::default() }));
        set_box(&subject, Some(ElementBox { width: bad, ..ElementBox::default() }));
        update(&doc, 0.0);
        assert_eq!(percent(&timeline), 25.0);
    }
}

#[test]
fn percentages_in_a_blended_transform_count_of_the_laid_out_box() {
    let _test = begin("percentages_in_a_blended_transform_count_of_the_laid_out_box");
    let (doc, mut layout) = laid_out("#a { width: 180px; padding: 0 10px; height: 100px } #a.wide { width: 380px }", "<div id=a></div>");
    let a = element(&doc, "#a");
    update(&doc, 0.0);
    // Lists of different functions are blended as matrices, which need the size of the border box.
    let keyframes = [Keyframe::new().property("transform", "translateX(50%)"), Keyframe::new().property("transform", "scale(1) translateX(100%)")];
    animate(&a, &keyframes, &AnimateOptions { timing: Timing::duration(1000.0), ..AnimateOptions::default() }).unwrap();
    update(&doc, 0.0);
    update(&doc, 500.0);
    assert_eq!(value(&doc, "#a", "transform"), "matrix(1, 0, 0, 1, 150, 0)");

    a.set_attribute("class", "wide").unwrap();
    layout.update().unwrap();
    update(&doc, 500.0);
    assert_eq!(value(&doc, "#a", "transform"), "matrix(1, 0, 0, 1, 300, 0)");

    // What the program says comes first.
    set_box(&a, Some(ElementBox { x: 0.0, y: 0.0, width: 100.0, height: 100.0 }));
    assert_eq!(value(&doc, "#a", "transform"), "matrix(1, 0, 0, 1, 75, 0)");
}

#[test]
fn a_scroll_timeline_of_a_laid_out_scroll_container() {
    let _test = begin("a_scroll_timeline_of_a_laid_out_scroll_container");
    let (doc, mut layout) = laid_out(
        "#scroller { overflow: hidden; width: 100px; height: 100px; border: 3px solid } #content { width: 300px; height: 500px }",
        "<div id=scroller><div id=content></div></div><div id=a></div>",
    );
    let scroller = element(&doc, "#scroller");
    let (vertical, horizontal) = (Timeline::scroll(&scroller, ScrollAxis::Y), Timeline::scroll(&scroller, ScrollAxis::X));
    animate(&element(&doc, "#a"), &fade(), &AnimateOptions { timeline: OnTimeline::Of(vertical.clone()), ..AnimateOptions::default() }).unwrap();
    // The layout alone: a scroll container at its start.
    update(&doc, 0.0);
    assert_eq!((percent(&vertical), percent(&horizontal)), (0.0, 0.0));
    assert_eq!(value(&doc, "#a", "opacity"), "0");

    scroll_to(&doc, &layout, "#scroller", 150.0, 100.0);
    update(&doc, 16.0);
    update(&doc, 32.0);
    assert_eq!((percent(&vertical), percent(&horizontal)), (25.0, 75.0));
    assert_eq!(value(&doc, "#a", "opacity"), "0.25");

    // Of longer content the same distance is a smaller part.
    element(&doc, "#content").set_attribute("style", "height: 1100px").unwrap();
    layout.update().unwrap();
    scroll_to(&doc, &layout, "#scroller", 150.0, 100.0);
    update(&doc, 48.0);
    assert_eq!(percent(&vertical), 10.0);

    // Without the program's word the layout counts again, and what does not scroll any more has no scroll position.
    set_scroll_container(&scroller, None);
    update(&doc, 64.0);
    assert_eq!(percent(&vertical), 0.0);
    scroller.set_attribute("style", "overflow: visible").unwrap();
    layout.update().unwrap();
    update(&doc, 80.0);
    assert_eq!(vertical.current_time(), None);
}

#[test]
fn the_viewport_is_a_scroll_container() {
    let _test = begin("the_viewport_is_a_scroll_container");
    let (doc, mut layout) = laid_out("#before { height: 100px } #a { height: 200px } #after { height: 1000px }", "<div id=before></div><div id=a></div><div id=after></div>");
    let scroll = Timeline::scroll(&doc.node(), ScrollAxis::Block);
    let view = Timeline::view(&element(&doc, "#a"), ScrollAxis::Block, "auto").unwrap();
    update(&doc, 0.0);
    // The subject is in view from 100 - 600 to 300, so 500 of 800 are behind it at 0.
    assert_eq!((percent(&scroll), percent(&view)), (0.0, 62.5));

    // At 200% the viewport shows 300px of the page: from 100 - 300 to 300, with 200 of 500 behind it.
    cssstyle::set_environment(&doc, &Environment { page_zoom: 2.0, ..Environment::new(800, 600) }).unwrap();
    layout.update().unwrap();
    update(&doc, 16.0);
    assert_eq!((percent(&scroll), percent(&view)), (0.0, 40.0));
}

/// `#a` in a scroll container that is 100px high.
const VIEWED: &str = "<div id=scroller><div id=before></div><div id=a><span id=text>text</span></div><div id=after></div></div>";
const VIEWED_STYLE: &str = "#scroller { overflow: hidden; height: 100px; margin: 30px; border: 5px solid; position: relative }\
    #before { height: 200px } #a { height: 50px } #after { height: 500px }";

#[test]
fn a_view_timeline_finds_its_subject_in_the_layout() {
    let _test = begin("a_view_timeline_finds_its_subject_in_the_layout");
    let (doc, mut layout) = laid_out(
        &format!(
            "{VIEWED_STYLE} @keyframes fade {{ from {{ opacity: 0 }} to {{ opacity: 1 }} }}\
             #a {{ animation: fade linear; animation-timeline: view(); transform: translateY(40px) }}"
        ),
        VIEWED,
    );
    let timeline = Timeline::view(&element(&doc, "#a"), ScrollAxis::Block, "auto").unwrap();
    assert_eq!(timeline.source().and_then(|source| source.attribute("id")).as_deref(), Some("scroller"));
    // Its border box comes into view at 200 - 100 and is gone at 250; a transform does not count.
    for (scroll_top, expected) in [(100.0, 0.0), (175.0, 50.0), (250.0, 100.0)] {
        scroll_to(&doc, &layout, "#scroller", 0.0, scroll_top);
        update(&doc, 0.0);
        assert_eq!(timeline.offsets(), Some((100.0, 250.0)));
        assert_eq!(percent(&timeline), expected);
    }
    scroll_to(&doc, &layout, "#scroller", 0.0, 175.0);
    update(&doc, 16.0);
    update(&doc, 32.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.5");

    // A node that goes takes effect with the next layout.
    element(&doc, "#scroller").remove_child(&element(&doc, "#before")).unwrap();
    update(&doc, 48.0);
    layout.update().unwrap();
    update(&doc, 64.0);
    assert_eq!(timeline.offsets(), Some((-100.0, 50.0)));
}

/// By the specification a view timeline ignores where a sticky box is now, and lasts longer by the distance that it can stick.
#[test]
fn a_view_timeline_of_a_sticky_box() {
    let _test = begin("a_view_timeline_of_a_sticky_box");
    // The content is 750px high, with the box at 200. Without sticking it is in view from 200 - 100 to 250.
    let offsets = |style: &str, body: &str| {
        let (doc, layout) = laid_out(&format!("{VIEWED_STYLE} {style}"), body);
        let timeline = Timeline::view(&element(&doc, "#a"), ScrollAxis::Block, "auto").unwrap();
        let found: Vec<_> = [0.0, 225.0, 400.0]
            .into_iter()
            .map(|scroll_top| {
                scroll_to(&doc, &layout, "#scroller", 0.0, scroll_top);
                update(&doc, 0.0);
                timeline.offsets().unwrap()
            })
            .collect();
        assert!(found.iter().all(|offsets| *offsets == found[0]), "{style}: the scroll position changes {found:?}");
        found[0]
    };
    assert_eq!(offsets("", VIEWED), (100.0, 250.0));
    // At the top it sticks from 200 on, until the end of the content is there, 500px later.
    assert_eq!(offsets("#a { position: sticky; top: 0 }", VIEWED), (100.0, 750.0));
    // At the bottom it is in view from the start of the content, 200px earlier.
    assert_eq!(offsets("#a { position: sticky; bottom: 0 }", VIEWED), (-100.0, 250.0));
    // What is inside a sticky box moves with it, which its containing block stops.
    let inside = "<div id=scroller><div id=before></div><div id=group><div id=bar><div id=a></div></div><div id=rest></div></div><div id=after></div></div>";
    assert_eq!(offsets("#rest { height: 100px } #bar { position: sticky; top: 0 }", inside), (100.0, 350.0));
}

#[test]
fn a_view_timeline_of_an_inline_element() {
    let _test = begin("a_view_timeline_of_an_inline_element");
    let (doc, layout) = laid_out("#before { height: 1000px } #after { height: 1000px }", "<div id=before></div>aa <span id=a>bbb</span><div id=after></div>");
    let a = element(&doc, "#a");
    let (vertical, horizontal) = (Timeline::view(&a, ScrollAxis::Y, "auto").unwrap(), Timeline::view(&a, ScrollAxis::X, "auto").unwrap());
    scroll_to(&doc, &layout, "html", 0.0, 705.0);
    update(&doc, 0.0);
    // One line of 10px, and three characters behind three others.
    assert_eq!(vertical.offsets(), Some((400.0, 1010.0)));
    assert_eq!(percent(&vertical), 50.0);
    assert_eq!(horizontal.offsets(), Some((-770.0, 60.0)));
}

#[test]
fn a_view_timeline_compares_boxes_of_different_zoom() {
    let _test = begin("a_view_timeline_compares_boxes_of_different_zoom");
    let progress = |zoom: &str| {
        let (doc, _layout) = laid_out(&format!("{VIEWED_STYLE} #before {{ height: 50px }} {zoom}"), VIEWED);
        let timeline = Timeline::view(&element(&doc, "#a"), ScrollAxis::Block, "auto").unwrap();
        update(&doc, 0.0);
        percent(&timeline)
    };
    // In view from 50 - 100 to 100.
    assert_eq!(progress(""), 33.33);
    // The subject is 100px high for its container, so it is in view until 150.
    assert_eq!(progress("#a { zoom: 2 }"), 25.0);
    // Everything twice as large is the same place on the timeline.
    assert_eq!(progress("#scroller { zoom: 2 }"), 33.33);
}

#[test]
fn the_boxes_of_before_and_after_are_known() {
    let _test = begin("the_boxes_of_before_and_after_are_known");
    let (doc, mut layout) = laid_out(
        "#a::before, #a::after { content: ''; display: block; width: 100px; height: 20px } #a::after { width: 200px }",
        "<div id=a></div>",
    );
    let a = element(&doc, "#a");
    update(&doc, 0.0);
    // The box of their element, which is the one a program can name, is another one.
    set_box(&a, Some(ElementBox { x: 0.0, y: 0.0, width: 800.0, height: 40.0 }));
    let keyframes = [Keyframe::new().property("transform", "translateX(50%)"), Keyframe::new().property("transform", "scale(1) translateX(100%)")];
    for pseudo_element in ["::before", "::after"] {
        let options =
            AnimateOptions { timing: Timing::duration(1000.0), pseudo_element: Some(pseudo_element.to_string()), ..AnimateOptions::default() };
        animate(&a, &keyframes, &options).unwrap();
    }
    update(&doc, 0.0);
    update(&doc, 500.0);
    let transform = |pseudo_element| get_computed_style(&a, pseudo_element).unwrap().property("transform").unwrap();
    // The boxes have the styles they were laid out with, and the computed style is ahead of them until the next layout.
    for _ in 0..2 {
        assert_eq!(transform("::before"), "matrix(1, 0, 0, 1, 75, 0)");
        assert_eq!(transform("::after"), "matrix(1, 0, 0, 1, 150, 0)");
        layout.update().unwrap();
    }
}

#[test]
fn the_style_of_before_and_after_is_the_one_of_now() {
    let _test = begin("the_style_of_before_and_after_is_the_one_of_now");
    let (doc, mut layout) = laid_out(
        "@keyframes grow { from { width: 100px } to { width: 200px } } #a::before, #a::after { content: ''; display: block; height: 20px }\
         #a::before { animation: grow 1s linear } #a::after { opacity: 1; transition: opacity 1s linear } #a.off::after { opacity: 0 }",
        "<div id=a></div>",
    );
    let a = element(&doc, "#a");
    let read = |pseudo_element, property| get_computed_style(&a, pseudo_element).unwrap().property(property).unwrap();
    update(&doc, 0.0);
    a.set_attribute("class", "off").unwrap();
    update(&doc, 0.0);
    for (time, width, opacity) in [(250.0, "125px", "0.75"), (500.0, "150px", "0.5")] {
        update(&doc, time);
        assert_eq!((read("::before", "width").as_str(), read("::after", "opacity").as_str()), (width, opacity));
    }
    layout.update().unwrap();
    update(&doc, 750.0);
    assert_eq!((read("::before", "width").as_str(), read("::after", "opacity").as_str()), ("175px", "0.25"));
}
