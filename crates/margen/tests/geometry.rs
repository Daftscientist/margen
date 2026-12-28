//! The Layout engine in a window: what elements report about their geometry, and how long an answer holds.
//!
//! The first test runs the shared geometry cases (bindings/conformance/geometry.json), which C, C++, Python and Bun run
//! too. The others check what a list of pages cannot say.

use std::sync::{Arc, Weak};

use margen::cssom::HtmlElementCssom;
use margen::cssom_view::{DocumentCssomView, ElementCssomView, HtmlElementCssomView, RangeCssomView};
use margen::dom::{Document, Element, EventListener, ShadowRootInit, ShadowRootMode};
use margen::html::{DomImplementationHtml, HtmlElement, HtmlInputElement, ShadowRootHtml};
use margen::{Engine, Window, WindowInit};
use serde_json::Value as Json;

const LAYOUT: &[Engine] = &[Engine::Style, Engine::Layout];

fn window(html: &str, engines: &[Engine]) -> Window {
    Window::new(WindowInit { html: Some(html.into()), width: 800, height: 600, engines: engines.to_vec(), ..Default::default() }).unwrap()
}

fn element(document: &Document, selector: &str) -> Element {
    document.query_selector(selector).unwrap().unwrap_or_else(|| panic!("no element matches {selector}"))
}

fn html_element(document: &Document, selector: &str) -> HtmlElement {
    HtmlElement::downcast(&element(document, selector)).unwrap()
}

fn numbers(value: &Json) -> Vec<f64> {
    value.as_array().unwrap().iter().map(|n| n.as_f64().unwrap()).collect()
}

/// Compares every geometry member of the elements a case lists with the values it gives.
fn check(case: &str, document: &Document, expected: &Json) {
    for want in expected.as_array().unwrap() {
        let selector = want["selector"].as_str().unwrap();
        let what = |member: &str| format!("{case}: {member} of {selector}");
        let target = html_element(document, selector);
        let r = target.get_bounding_client_rect().unwrap();
        assert_eq!(vec![r.x(), r.y(), r.width(), r.height()], numbers(&want["boundingClientRect"]), "{}", what("getBoundingClientRect"));
        let list = target.get_client_rects().unwrap();
        let rects: Vec<Vec<f64>> = (0..list.length()).map(|i| list.item(i).unwrap().unwrap()).map(|r| vec![r.x(), r.y(), r.width(), r.height()]).collect();
        assert_eq!(rects, want["clientRects"].as_array().unwrap().iter().map(numbers).collect::<Vec<_>>(), "{}", what("getClientRects"));
        let parent = target.offset_parent().unwrap();
        assert!(parent == want["offsetParent"].as_str().map(|s| element(document, s)), "{}", what("offsetParent"));
        let ints = |values: [i32; 4]| values.map(f64::from).to_vec();
        assert_eq!(
            ints([target.offset_left().unwrap(), target.offset_top().unwrap(), target.offset_width().unwrap(), target.offset_height().unwrap()]),
            numbers(&want["offset"]),
            "{}",
            what("offset*")
        );
        assert_eq!(
            ints([target.client_left().unwrap(), target.client_top().unwrap(), target.client_width().unwrap(), target.client_height().unwrap()]),
            numbers(&want["client"]),
            "{}",
            what("client*")
        );
        assert_eq!(
            ints([target.scroll_left().unwrap(), target.scroll_top().unwrap(), target.scroll_width().unwrap(), target.scroll_height().unwrap()]),
            numbers(&want["scroll"]),
            "{}",
            what("scroll*")
        );
    }
}

#[test]
fn the_shared_geometry_cases() {
    let path = concat!(env!("CARGO_MANIFEST_DIR"), "/../../bindings/conformance/geometry.json");
    let spec: Json = serde_json::from_str(&std::fs::read_to_string(path).unwrap()).unwrap();
    let cases = spec["cases"].as_array().unwrap();
    assert!(!cases.is_empty());
    for case in cases {
        let id = case["id"].as_str().unwrap();
        let engines = match case.get("engines") {
            None => LAYOUT.to_vec(),
            Some(names) => names
                .as_array()
                .unwrap()
                .iter()
                .map(|name| match name.as_str().unwrap() {
                    "Style" => Engine::Style,
                    "Layout" => Engine::Layout,
                    other => panic!("{id}: no engine is called {other}"),
                })
                .collect(),
        };
        let window = Window::new(WindowInit {
            html: Some(case["html"].as_str().unwrap().into()),
            width: case["width"].as_u64().unwrap() as u32,
            height: case["height"].as_u64().unwrap() as u32,
            engines,
            ..Default::default()
        })
        .unwrap();
        let document = window.document();
        check(id, &document, &case["elements"]);
        if let Some(change) = case.get("change") {
            let text = |key: &str| change[key].as_str().unwrap();
            element(&document, text("selector")).set_attribute(text("attribute"), text("value")).unwrap();
            check(id, &document, &case["after"]);
        }
        if let Some(want) = case.get("error") {
            let target = html_element(&document, want["selector"].as_str().unwrap());
            for error in [target.get_bounding_client_rect().err().expect(id), target.offset_width().expect_err(id)] {
                assert_eq!(error.name, want["name"].as_str().unwrap(), "{id}");
                for part in want["says"].as_array().unwrap() {
                    assert!(error.message.contains(part.as_str().unwrap()), "{id}: {}", error.message);
                }
            }
        }
    }
}

#[test]
fn text_is_measured_with_the_bundled_fonts() {
    let window = window("<!doctype html><style>div { width: 60px }</style><b>word</b><div><i>several words on several lines</i></div>", LAYOUT);
    let document = window.document();
    let word = element(&document, "b").get_bounding_client_rect().unwrap();
    assert!(word.width() > 10.0 && word.height() > 10.0, "{} by {}", word.width(), word.height());
    // An inline box has a rectangle for each line it is on.
    assert!(element(&document, "i").get_client_rects().unwrap().length() > 1);
}

#[test]
fn an_answer_follows_every_kind_of_change() {
    let window = window("<!doctype html><style id=sheet>body, p { margin: 0 } p { height: 10px }</style><p id=a></p><p id=b></p>", LAYOUT);
    let document = window.document();
    let b = html_element(&document, "#b");
    let top = || b.offset_top().unwrap();
    assert_eq!(top(), 10, "below #a");

    let inserted = document.create_element("p", None).unwrap();
    let a = element(&document, "#a");
    a.parent_node().unwrap().insert_before(&inserted, Some(&a)).unwrap();
    assert_eq!(top(), 10 + 10, "an element was inserted");
    html_element(&document, "#a").style().set_property("height", "25px", None).unwrap();
    assert_eq!(top(), 10 + 25, "an inline style changed through the CSSOM");
    element(&document, "#sheet").set_text_content(Some("body, p { margin: 0 } p { height: 30px }")).unwrap();
    assert_eq!(top(), 30 + 25, "a style sheet changed");
    inserted.remove().unwrap();
    assert_eq!(top(), 25, "an element was removed");
    assert_eq!(html_element(&document, "#b").offset_height().unwrap(), 30);

    // An element that is not in the document has no box.
    let loose = HtmlElement::downcast(&inserted).unwrap();
    assert_eq!((loose.offset_width().unwrap(), loose.offset_parent().unwrap().is_none()), (0, true));
}

#[test]
fn a_state_that_changes_from_script_changes_styles_and_geometry() {
    let page = "<!doctype html><style>input { display: none } div { height: 10px } input:checked + div { height: 50px }</style><input type=checkbox><div></div>";
    let window = window(page, LAYOUT);
    let document = window.document();
    let input = HtmlInputElement::downcast(&element(&document, "input")).unwrap();
    let div = html_element(&document, "div");
    let heights = || (window.get_computed_style(&div, None).unwrap().get_property_value("height").unwrap(), div.offset_height().unwrap());
    assert_eq!(heights(), ("10px".into(), 10));
    // No attribute and no node changes here, only whether the box is checked.
    input.set_checked(true).unwrap();
    assert_eq!(heights(), ("50px".into(), 50));
    input.set_checked(false).unwrap();
    assert_eq!(heights(), ("10px".into(), 10));
}

#[test]
fn an_element_that_moves_is_laid_out_with_the_styles_of_its_new_place() {
    let first = window("<!doctype html><style>#m { height: 10px }</style><div id=m></div>", LAYOUT);
    let second = window("<!doctype html><style>#m { height: 44px } section #m { height: 7px }</style><section></section>", LAYOUT);
    let moved = html_element(&first.document(), "#m");
    assert_eq!(moved.offset_height().unwrap(), 10);

    // Nothing in the second window has been laid out or styled yet.
    let body = element(&second.document(), "body");
    body.append_child(&moved).unwrap();
    assert_eq!(moved.offset_height().unwrap(), 44, "it has the rules of the window it is in now");

    // Within one document, with a change that drops the styles of the document while the element is out of it.
    moved.remove().unwrap();
    html_element(&second.document(), "body").style().set_property("margin", "0", None).unwrap();
    element(&second.document(), "section").append_child(&moved).unwrap();
    assert_eq!(moved.offset_height().unwrap(), 7);
}

#[test]
fn a_shadow_root_shows_its_own_content() {
    let window = window("<!doctype html><style>body { margin: 0 }</style><div id=host><p style='height: 30px; margin: 0'></p></div>", LAYOUT);
    let document = window.document();
    let (host, child) = (html_element(&document, "#host"), html_element(&document, "p"));
    assert_eq!((host.offset_height().unwrap(), child.offset_height().unwrap()), (30, 30));
    // The child has no slot, so it is not displayed any more.
    let root = element(&document, "#host").attach_shadow(&ShadowRootInit { mode: ShadowRootMode::Open, ..Default::default() }).unwrap();
    assert_eq!((host.offset_height().unwrap(), child.offset_height().unwrap()), (0, 0));
    root.set_inner_html("<div style='height: 12px'></div><slot></slot>").unwrap();
    assert_eq!((host.offset_height().unwrap(), child.offset_height().unwrap(), child.offset_top().unwrap()), (42, 30, 12));
}

#[test]
fn a_document_that_outlives_its_window_still_has_geometry_and_is_freed() {
    let alive = Arc::new(());
    let watch: Weak<()> = Arc::downgrade(&alive);
    let window = window("<!doctype html><style>p { margin: 0; height: 10px }</style><p></p>", LAYOUT);
    let document = window.document();
    let p = html_element(&document, "p");
    // The listener, and what it holds, lives exactly as long as the document's tree.
    p.add_event_listener("x", Some(&EventListener::new(move |_| drop(alive.clone()))), None).unwrap();
    assert_eq!(p.offset_height().unwrap(), 10);

    let second = window.clone();
    drop(window);
    assert_eq!(p.offset_height().unwrap(), 10, "another handle still holds the window");
    drop(second);
    p.set_attribute("style", "height: 20px").unwrap();
    assert_eq!(p.offset_height().unwrap(), 20);
    assert!(p.offset_parent().unwrap() == Some(element(&document, "body")));
    assert!(watch.upgrade().is_some());
    drop(document);
    drop(p);
    assert!(watch.upgrade().is_none(), "a layout kept the document alive");

    // And when the window goes last, with a layout it kept.
    let alive = Arc::new(());
    let watch = Arc::downgrade(&alive);
    let window = self::window("<!doctype html><p>text</p>", LAYOUT);
    let p = html_element(&window.document(), "p");
    p.add_event_listener("x", Some(&EventListener::new(move |_| drop(alive.clone()))), None).unwrap();
    assert!(p.offset_height().unwrap() > 0);
    drop(p);
    drop(window);
    assert!(watch.upgrade().is_none(), "the window's layout kept the document alive");

    // What waits for the event loop (the toggle event of an element that opened) goes with the window too.
    let alive = Arc::new(());
    let watch = Arc::downgrade(&alive);
    let window = self::window("<!doctype html><details><summary></summary><p>text</p></details>", LAYOUT);
    let details = html_element(&window.document(), "details");
    details.add_event_listener("x", Some(&EventListener::new(move |_| drop(alive.clone()))), None).unwrap();
    let closed = details.offset_height().unwrap();
    details.set_attribute("open", "").unwrap();
    assert!(details.offset_height().unwrap() > closed);
    drop(details);
    drop(window);
    assert!(watch.upgrade().is_none(), "a waiting event kept the document alive");
}

#[test]
fn nothing_is_at_a_point_outside_the_viewport() {
    // The web's answer there needs no layout, so a window gives it whatever engines it runs. Inside, it is an error.
    for engines in [&[Engine::Style][..], LAYOUT] {
        let document = window("<!doctype html><p>text</p>", engines).document();
        let root = element(&document, "p").attach_shadow(&ShadowRootInit { mode: ShadowRootMode::Open, ..Default::default() }).unwrap();
        for (x, y) in [(-1.0, 5.0), (5.0, -1.0), (801.0, 5.0), (5.0, 601.0)] {
            assert!(document.element_from_point(x, y).unwrap().is_none(), "{x}, {y}");
            assert!(document.elements_from_point(x, y).unwrap().is_empty(), "{x}, {y}");
            assert!(root.element_from_point(x, y).unwrap().is_none(), "{x}, {y}");
        }
        for (x, y) in [(0.0, 0.0), (800.0, 600.0)] {
            assert_eq!(document.element_from_point(x, y).err().unwrap().name, "NotSupportedError", "{x}, {y}");
            assert_eq!(document.elements_from_point(x, y).err().unwrap().name, "NotSupportedError", "{x}, {y}");
        }
        // A wrong argument is reported before anything else.
        for (x, y) in [(f64::NAN, 5.0), (5.0, f64::INFINITY)] {
            assert_eq!(document.element_from_point(x, y).err().unwrap().name, "TypeError", "{x}, {y}");
            assert_eq!(document.elements_from_point(x, y).err().unwrap().name, "TypeError", "{x}, {y}");
        }
    }
}

#[test]
fn what_layout_does_not_answer_is_an_error_that_says_so() {
    let window = window("<!doctype html><p>text</p>", LAYOUT);
    let document = window.document();
    let p = element(&document, "p");
    let range = document.create_range().unwrap();
    range.select_node_contents(&p).unwrap();
    let refused = [
        ("Element.scrollTo", p.scroll_to_x_y(0.0, 10.0).err()),
        ("Element.scrollTop", p.set_scroll_top(10).err()),
        ("Element.scrollIntoView", p.scroll_into_view(None).err()),
        ("Element.checkVisibility", p.check_visibility(None).err()),
        ("Document.elementFromPoint", document.element_from_point(1.0, 1.0).err()),
        ("Range.getBoundingClientRect", range.get_bounding_client_rect().err()),
    ];
    for (member, error) in refused {
        let error = error.unwrap_or_else(|| panic!("{member} is not answered yet"));
        assert_eq!(error.name, "NotSupportedError", "{member}");
        assert!(error.message.starts_with(member), "{}", error.message);
    }
    assert_eq!(p.scroll_top().unwrap(), 0, "nothing is scrolled");
    assert!(document.scrolling_element().is_some());

    // A document that is in no window is not displayed: its elements have no box, as in a browser.
    let other = document.implementation().create_html_document(Some("another")).unwrap();
    let body = html_element(&other, "body");
    assert_eq!((body.offset_width().unwrap(), body.get_client_rects().unwrap().length()), (0, 0));
}

/// Boxes that ended the program in the layout without a render tree, which a window used before (KI-72).
#[test]
fn sizes_from_the_content_and_tables_with_missing_cells() {
    let window = window(
        "<!doctype html><style>body { margin: 0; font: 20px/20px Ahem } table { border-collapse: collapse } td { padding: 0; border: 2px solid; \
         width: 20px; height: 20px }</style><div id=min style='width: min-content'>XX X</div><div id=max style='width: max-content'>XX X</div>\
         <div id=fit style='max-width: fit-content; height: 10px'></div><div id=floor style='width: 0; min-width: min-content'>XX X</div>\
         <table id=table><tr><td><td rowspan=2><tr><td><tr><td></table>",
        LAYOUT,
    );
    let document = window.document();
    let width = |selector| html_element(&document, selector).offset_width().unwrap();
    let words = |selector| html_element(&document, selector).client_height().unwrap() / 20;
    assert!(width("#min") > 0 && width("#min") < width("#max"), "{} {}", width("#min"), width("#max"));
    assert_eq!(width("#floor"), width("#min"));
    assert_eq!((words("#min"), words("#max")), (2, 1));
    assert_eq!(html_element(&document, "#fit").offset_height().unwrap(), 10);
    assert_eq!(html_element(&document, "#table").offset_height().unwrap(), 3 * 20 + 4 * 2, "three rows and their shared borders");
    assert_eq!(width("#table"), 2 * 20 + 3 * 2);
}

#[test]
fn a_rectangle_has_the_transforms_in_three_dimensions() {
    let page = "<!doctype html><style>body { margin: 0 } div { width: 200px; height: 200px } .turned { transform: rotateY(-60deg) } \
        .back { transform: rotateY(60deg) }</style>\
        <div class=turned style='transform-style: preserve-3d'><div class=back id=space></div></div><div class=turned><div class=back id=flat></div></div>";
    let window = window(page, LAYOUT);
    let width = |selector| element(&window.document(), selector).get_bounding_client_rect().unwrap().width();
    // Turned there and back in the same space it is as wide as it was; flat, each turn halves it.
    assert_eq!((width("#space").round(), width("#flat").round()), (200.0, 50.0));
}

/// Text in an element with `display: contents` is content of the box around that element, so the line has at least the height
/// that box gives it, also in a page without a doctype, where a box without text of its own gives none.
#[test]
fn text_in_display_contents_is_content_of_the_box_around_it() {
    for doctype in ["<!doctype html>", ""] {
        let page = format!(
            "{doctype}<style>body {{ line-height: 60px }}</style><p id=short><i style='display: contents; line-height: 4px'>x</i></p>\
             <p id=inner><b><i style='display: contents; line-height: 4px'>x</i></b></p><p id=nested><i style='line-height: 4px'>x</i></p>"
        );
        let window = window(&page, LAYOUT);
        let height = |selector| html_element(&window.document(), selector).offset_height().unwrap();
        assert_eq!((height("#short"), height("#inner")), (60, 60), "{doctype}");
        // An inline box is no "display: contents": without a doctype its own line height counts alone.
        assert_eq!(height("#nested") < 60, doctype.is_empty());
    }
}

/// `line-clamp` has no effect on a box with columns, whatever clamps the lines around it.
#[test]
fn columns_do_not_clamp_their_lines() {
    let page = "<!doctype html><style>body { line-height: 20px } div { columns: 1 }</style><div id=t style='STYLE'>one<br>two<br>three</div>";
    let height = |style: &str| {
        let window = window(&page.replace("STYLE", style), LAYOUT);
        html_element(&window.document(), "#t").offset_height().unwrap()
    };
    assert_eq!((height("line-clamp: 2"), height("line-clamp: 2; columns: auto")), (60, 40));
}

/// `display: ruby` arranges the content of an inline box or a block container. A form control, a fieldset and an `<svg>`
/// arrange their own content whatever `display` says, so the ruby types are to them what `inline` is. Their children still get an
/// inline `display`, like all children of an element with a ruby type, which a slider's track and a `<legend>` show in their size.
#[test]
fn a_control_with_a_ruby_display_type_is_still_a_control() {
    let elements = [
        "<button id=t style='display: DISPLAY'>two<b>words</b></button>",
        "<input id=t type=reset style='display: DISPLAY'>",
        "<input id=t value=text style='display: DISPLAY'>",
        "<input id=t type=range style='display: DISPLAY'>",
        "<input id=t type=file style='display: DISPLAY'>",
        "<select id=t style='display: DISPLAY'><option>one</select>",
        "<textarea id=t style='display: DISPLAY'>text</textarea>",
        "<fieldset id=t style='display: DISPLAY'><legend>name</legend>text</fieldset>",
        "<svg id=t style='display: DISPLAY'><text>text</text></svg>",
    ];
    let places = ["PAGE", "<ruby>PAGE</ruby>", "<ruby>PAGE<rt>note</rt></ruby>", "<ruby>base<rt>PAGE</rt></ruby>", "<ruby style='display: block ruby'>PAGE base</ruby>"];
    let size = |page: &str| {
        let window = window(page, LAYOUT);
        let rect = element(&window.document(), "#t").get_bounding_client_rect().unwrap();
        (rect.width(), rect.height())
    };
    let mut wrong = String::new();
    for element in elements {
        for place in places {
            let page = |display: &str| format!("<!DOCTYPE html>{}", place.replace("PAGE", &element.replace("DISPLAY", display)));
            let expected = size(&page("inline"));
            assert!(expected.0 > 0.0 && expected.1 > 0.0, "{}", page("inline"));
            for display in ["ruby", "ruby-base"] {
                let found = size(&page(display));
                let children_show_it = element.contains("type=range") || element.starts_with("<fieldset");
                if children_show_it {
                    assert!(found.0 > 0.0 && found.1 > 0.0, "{}", page(display));
                } else if found != expected {
                    wrong += &format!("{}\n  {found:?}, with display: inline {expected:?}\n", page(display));
                }
            }
        }
    }
    assert!(wrong.is_empty(), "{wrong}");
}

/// Layout scrolls a container to a snap position by itself: "content must come to rest on a snap position" (CSS Scroll
/// Snap 1, `mandatory`). A window has no mouse and no painter to tell about it.
#[test]
fn a_scroll_container_comes_to_rest_on_its_snap_position() {
    let window = window(
        "<!DOCTYPE html><style>body { margin: 0 } #box { display: flex; width: 100px; height: 50px; overflow: hidden; scroll-snap-type: x mandatory }
         #box > * { flex: none; width: 300px; height: 10px } #box > .snap { width: 60px; scroll-snap-align: center }</style>
         <div id=box><div></div><div class=snap></div><div></div></div>",
        LAYOUT,
    );
    let document = window.document();
    let (container, item) = (element(&document, "#box"), element(&document, ".snap"));
    // The middle of the item, at 330px, is in the middle of the container, which is 100px wide.
    assert_eq!(container.scroll_left().unwrap(), 280);
    assert_eq!(item.get_bounding_client_rect().unwrap().x(), 20.0);
    // The item keeps its place in the container when the content before it grows.
    element(&document, "#box > div").set_attribute("style", "width: 400px").unwrap();
    assert_eq!(item.get_bounding_client_rect().unwrap().x(), 20.0);
    assert_eq!(container.scroll_left().unwrap(), 380);
}
