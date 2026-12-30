//! The Layout engine in a window: what elements report about their geometry, and how long an answer holds.
//!
//! The first test runs the shared geometry cases (bindings/conformance/geometry.json), which C, C++, Python and Bun run
//! too. The others check what a list of pages cannot say.

use std::sync::{Arc, Weak};

use margen::cssom::HtmlElementCssom;
use margen::cssom_view::{
    CheckVisibilityOptions, DocumentCssomView, ElementCssomView, HtmlElementCssomView, HtmlImageElementCssomView, RangeCssomView,
};
use margen::dom::{Document, Element, EventListener, ShadowRootInit, ShadowRootMode};
use margen::html::{DomImplementationHtml, HtmlElement, HtmlImageElement, HtmlInputElement, ShadowRootHtml};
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
    // The web's answer there needs no layout, so a window gives it whatever engines it runs. Inside, it needs Layout.
    for engines in [&[Engine::Style][..], LAYOUT] {
        let document = window("<!doctype html><p>text</p>", engines).document();
        let root = element(&document, "p").attach_shadow(&ShadowRootInit { mode: ShadowRootMode::Open, ..Default::default() }).unwrap();
        for (x, y) in [(-1.0, 5.0), (5.0, -1.0), (801.0, 5.0), (5.0, 601.0)] {
            assert!(document.element_from_point(x, y).unwrap().is_none(), "{x}, {y}");
            assert!(document.elements_from_point(x, y).unwrap().is_empty(), "{x}, {y}");
            assert!(root.element_from_point(x, y).unwrap().is_none(), "{x}, {y}");
        }
        for (x, y) in [(0.0, 0.0), (799.0, 599.0)] {
            if engines.iter().any(|engine| matches!(engine, Engine::Layout)) {
                assert_eq!(at(&document, x, y).as_deref(), Some("html"), "{x}, {y}");
                continue;
            }
            for error in [document.element_from_point(x, y).err(), document.elements_from_point(x, y).err()] {
                let error = error.unwrap();
                assert!(error.name == "NotSupportedError" && error.message.contains("MARGEN_ENGINE_LAYOUT"), "{}", error.message);
            }
        }
        // A wrong argument is reported before anything else.
        for (x, y) in [(f64::NAN, 5.0), (5.0, f64::INFINITY)] {
            assert_eq!(document.element_from_point(x, y).err().unwrap().name, "TypeError", "{x}, {y}");
            assert_eq!(document.elements_from_point(x, y).err().unwrap().name, "TypeError", "{x}, {y}");
        }
    }
}

#[test]
fn a_range_has_the_rectangles_of_its_text_and_elements() {
    let page = "<!doctype html><style>body { margin: 0; line-height: 20px } i { display: block; height: 7px; width: 30px }</style>\
        <p style='margin: 0'>one <b>two</b><br>three</p><i></i>";
    let window = window(page, LAYOUT);
    let document = window.document();
    let (b, i) = (element(&document, "b"), element(&document, "i"));
    let range = document.create_range().unwrap();
    let rects = |range: &margen::dom::Range| {
        let list = range.get_client_rects().unwrap();
        (0..list.length()).map(|index| list.item(index).unwrap().unwrap()).map(|r| (r.x(), r.y(), r.width(), r.height())).collect::<Vec<_>>()
    };

    // All the text of an element is where the element is.
    let want = b.get_bounding_client_rect().unwrap();
    assert!(want.x() > 0.0 && want.width() > 0.0);
    range.select_node_contents(&b).unwrap();
    assert_eq!(rects(&range), [(want.x(), want.y(), want.width(), want.height())]);
    // One of its three letters is narrower.
    let text = b.first_child().unwrap();
    range.set_start(&text, 1).unwrap();
    range.set_end(&text, 2).unwrap();
    let letter = range.get_bounding_client_rect().unwrap();
    assert!(letter.x() > want.x() && letter.width() > 0.0 && letter.x() + letter.width() < want.x() + want.width());

    // An element that is all in the range gives its box, and the text after it a rectangle on the second line.
    range.select_node_contents(&element(&document, "body")).unwrap();
    let all = range.get_bounding_client_rect().unwrap();
    // Text can be higher than its line, so the first line may start above the page.
    assert_eq!((all.x(), all.y() + all.height()), (0.0, 47.0));
    assert!(all.y() <= 0.0);
    range.select_node(&i).unwrap();
    assert_eq!(rects(&range), [(0.0, 40.0, 30.0, 7.0)]);

    // It follows a change, and has nothing for what is not displayed.
    i.set_attribute("style", "height: 9px").unwrap();
    assert_eq!(rects(&range), [(0.0, 40.0, 30.0, 9.0)]);
    i.set_attribute("style", "display: none").unwrap();
    assert_eq!(rects(&range), []);

    // A window without layout says what is missing, and a document that outlived its window still answers.
    let styled = self::window(page, &[Engine::Style]);
    let error = styled.document().create_range().unwrap().get_client_rects().err().unwrap();
    assert!(error.name == "NotSupportedError" && error.message.contains("MARGEN_ENGINE_LAYOUT"), "{}", error.message);
    drop(window);
    range.select_node_contents(&b).unwrap();
    assert_eq!(rects(&range), [(want.x(), want.y(), want.width(), want.height())]);
}

#[test]
fn an_image_knows_where_it_is() {
    let window = window(
        "<!doctype html><style>body { margin: 0 } div { padding: 5px 0 0 12px }</style><div><img width=10 height=10></div><img id=off hidden>",
        LAYOUT,
    );
    let document = window.document();
    let place = |selector: &str| {
        let image = HtmlImageElement::downcast(&element(&document, selector)).unwrap();
        (image.x().unwrap(), image.y().unwrap())
    };
    element(&document, "img").set_attribute("style", "display: block").unwrap();
    assert_eq!((place("img"), place("#off")), ((12, 5), (0, 0)));
    element(&document, "div").set_attribute("style", "padding-left: 40px").unwrap();
    assert_eq!(place("img"), (40, 5));
}

#[test]
fn an_element_says_whether_it_is_visible() {
    let window = window(
        "<!doctype html><p id=shown>a</p><p id=off hidden><b>b</b></p><p id=contents style='display: contents'><i>c</i></p>\
         <p id=clear style='opacity: 0'>d</p><p id=invisible style='visibility: hidden'>e</p>\
         <p id=skipped style='content-visibility: hidden'><u>f</u></p>",
        LAYOUT,
    );
    let document = window.document();
    let visible = |selector: &str| element(&document, selector).check_visibility(None).unwrap();
    for (selector, want) in [("#shown", true), ("#off", false), ("#off b", false), ("#contents", false), ("#contents i", true)] {
        assert_eq!(visible(selector), want, "{selector}");
    }
    // The element is there, and what is inside it is not.
    assert_eq!((visible("#skipped"), visible("#skipped u")), (true, false));
    // These two count only when the caller says so.
    let strict = CheckVisibilityOptions { opacity_property: true, visibility_property: true, ..Default::default() };
    for selector in ["#clear", "#invisible"] {
        assert_eq!((visible(selector), element(&document, selector).check_visibility(Some(&strict)).unwrap()), (true, false), "{selector}");
    }
    element(&document, "#off").remove_attribute("hidden").unwrap();
    assert!(visible("#off b"));
}

/// The id of what is at a point, or the name of an element without one.
fn at(document: &Document, x: f64, y: f64) -> Option<String> {
    let name = |element: Element| if element.id().is_empty() { element.local_name() } else { element.id() };
    document.element_from_point(x, y).unwrap().map(name)
}

#[test]
fn the_element_at_a_point_is_the_topmost_one() {
    let window = window(
        "<!doctype html><style>body { margin: 0; height: 600px } div { position: absolute; width: 100px; height: 100px }</style>\
         <div id=under style='left: 0; top: 0'></div><div id=over style='left: 50px; top: 50px'></div>\
         <div id=glass style='left: 0; top: 0; width: 20px; height: 20px; pointer-events: none'></div>\
         <div id=moved style='left: 0; top: 0; width: 10px; height: 10px; transform: translate(300px, 200px) scale(2)'></div>\
         <div id=round style='left: 400px; top: 0; border-radius: 50%'></div>\
         <div id=clip style='left: 0; top: 300px; overflow: hidden'><div id=wide style='left: 0; top: 0; width: 200px'></div></div>",
        LAYOUT,
    );
    let document = window.document();
    let ids = |x, y| document.elements_from_point(x, y).unwrap().iter().map(|e| if e.id().is_empty() { e.local_name() } else { e.id() }).collect::<Vec<_>>();
    assert_eq!(ids(75.0, 75.0), ["over", "under", "body", "html"]);
    for (x, y, want) in [
        (10.0, 10.0, "under"),
        (75.0, 75.0, "over"),
        (145.0, 145.0, "over"),
        (160.0, 160.0, "body"),
        (300.0, 200.0, "moved"),
        (450.0, 50.0, "round"),
        (402.0, 2.0, "body"),
        (50.0, 350.0, "wide"),
        (150.0, 350.0, "body"),
    ] {
        assert_eq!(at(&document, x, y).as_deref(), Some(want), "at {x}, {y}");
    }
    // Nothing is outside the viewport.
    assert_eq!((at(&document, -1.0, 10.0), at(&document, 10.0, 601.0)), (None, None));

    // The answer follows a change.
    element(&document, "#under").set_attribute("style", "left: 0; top: 0; z-index: 1").unwrap();
    assert_eq!(at(&document, 75.0, 75.0).as_deref(), Some("under"));
    element(&document, "#under").remove().unwrap();
    assert_eq!((at(&document, 10.0, 10.0).as_deref(), at(&document, 75.0, 75.0).as_deref()), (Some("body"), Some("over")));
}

/// Kinds of boxes that ask a page for something in the engine: scroll bars, form controls, SVG, tables and shadow trees. A
/// window has no page, so each is asked for here. The areas of an image map are not found yet (docs/STUBS.md, "What is at a
/// point").
#[test]
fn a_point_finds_every_kind_of_box() {
    let window = window(
        "<!doctype html><style>body { margin: 0 } .row { height: 50px; position: relative } .row > * { position: absolute; left: 0; top: 0; \
         width: 80px; height: 40px; box-sizing: border-box }</style>\
         <div class=row><div id=scroller style='overflow: scroll; resize: both'><p style='height: 300px'>long</p></div></div>\
         <div class=row><button id=button>go</button></div>\
         <div class=row><input id=text value=words></div>\
         <div class=row><select id=select><option>one<option>two</select></div>\
         <div class=row><textarea id=area>words</textarea></div>\
         <div class=row><input id=range type=range></div>\
         <div class=row><img id=image width=80 height=40></div>\
         <div class=row><svg id=svg><rect id=rect x=10 y=10 width=20 height=20 /></svg></div>\
         <div class=row><table id=table><tr><td id=cell>x</table></div>\
         <div class=row><div id=host></div></div>\
         <div class=row><video id=video></video></div>",
        LAYOUT,
    );
    let document = window.document();
    let shadow = element(&document, "#host").attach_shadow(&ShadowRootInit { mode: ShadowRootMode::Open, ..Default::default() }).unwrap();
    shadow.set_inner_html("<b style='display: block; height: 40px'>in the shadow</b>").unwrap();
    let rows = ["scroller", "button", "text", "select", "area", "range", "image", "rect", "cell", "host", "video"];
    for (row, want) in rows.iter().enumerate() {
        let top = 50.0 * row as f64;
        assert_eq!(at(&document, 20.0, top + 20.0).as_deref(), Some(if *want == "scroller" { "p" } else { want }), "{want}");
        // The corner, where a scroll bar and the handle that resizes are.
        assert!(at(&document, 78.0, top + 38.0).is_some(), "the corner of {want}");
    }
    assert_eq!(shadow.element_from_point(20.0, 470.0).unwrap().unwrap().local_name(), "b");
}

#[test]
fn the_text_position_at_a_point() {
    let window = window("<!doctype html><style>body { margin: 0; line-height: 20px }</style><p style='margin: 0'>first line<br><b>second</b></p>", LAYOUT);
    let document = window.document();
    let place = |x, y| {
        let range = document.caret_range_from_point(x, y).unwrap().unwrap();
        assert!(range.collapsed());
        (range.start_container().node_value().unwrap(), range.start_offset())
    };
    assert_eq!(place(0, 10), ("first line".into(), 0));
    assert_eq!(place(500, 10), ("first line".into(), 10));
    assert_eq!(place(500, 30), ("second".into(), 6));
    let (_, middle) = place(20, 10);
    assert!(middle > 0 && middle < 10, "{middle}");
    assert!(document.caret_position_from_point(0.0, 10.0, None).unwrap().is_some());
    assert!(document.caret_range_from_point(-1, 10).unwrap().is_none(), "outside the viewport");
}

#[test]
fn what_layout_does_not_answer_is_an_error_that_says_so() {
    let window = window("<!doctype html><p>text</p>", LAYOUT);
    let document = window.document();
    let p = element(&document, "p");
    let error = p.current_css_zoom().err().expect("Element.currentCSSZoom is not answered yet");
    assert_eq!(error.name, "NotSupportedError");
    assert!(error.message.starts_with("Element.currentCSSZoom"), "{}", error.message);

    // A document that is in no window is not displayed: its elements have no box, as in a browser.
    let other = document.implementation().create_html_document(Some("another")).unwrap();
    let body = html_element(&other, "body");
    assert_eq!((body.offset_width().unwrap(), body.get_client_rects().unwrap().length()), (0, 0));
}

/// Boxes scroll when the program says so, as far as their content goes. The viewport stays at the start of the document, from which all
/// positions are given.
#[test]
fn boxes_scroll_and_the_viewport_does_not() {
    let window = window(
        "<!doctype html><style>body { margin: 0 } #box { overflow: hidden; width: 100px; height: 100px } #long { width: 300px; height: 400px }</style>\
         <div id=box><div id=long></div><p id=end style='margin: 0; height: 50px'></p></div><div style='height: 3000px'></div>",
        LAYOUT,
    );
    let document = window.document();
    let (scroller, end) = (element(&document, "#box"), element(&document, "#end"));
    let position = || (scroller.scroll_left().unwrap(), scroller.scroll_top().unwrap());
    let top = || end.get_bounding_client_rect().unwrap().top();

    scroller.set_scroll_top(120).unwrap();
    scroller.set_scroll_left(30).unwrap();
    assert_eq!((position(), top()), ((30, 120), 280.0));
    scroller.scroll_by_x_y(10.0, -20.0).unwrap();
    assert_eq!(position(), (40, 100));
    scroller.scroll_to_x_y(0.0, 5000.0).unwrap();
    assert_eq!((position(), top()), ((0, 350), 50.0));
    scroller.set_scroll_top(0).unwrap();
    end.scroll_into_view(None).unwrap();
    assert_eq!(position(), (0, 350));
    // The position stays when the page changes, as far as the content still allows it.
    element(&document, "#long").set_attribute("style", "height: 200px").unwrap();
    assert_eq!(position(), (0, 150));

    let root = document.scrolling_element().expect("the root element");
    root.set_scroll_top(500).unwrap();
    assert_eq!(root.scroll_top().unwrap(), 0);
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
