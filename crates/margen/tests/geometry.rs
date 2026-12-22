//! The Layout engine in a window: what elements report about their geometry, and how long an answer holds.
//!
//! The first test runs the shared geometry cases (bindings/conformance/geometry.json), which C, C++, Python and Bun run
//! too. The others check what a list of pages cannot say.

use std::sync::{Arc, Weak};

use margen::cssom::HtmlElementCssom;
use margen::cssom_view::{DocumentCssomView, ElementCssomView, HtmlElementCssomView, RangeCssomView};
use margen::dom::{Document, Element, EventListener};
use margen::html::{DomImplementationHtml, HtmlElement};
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
