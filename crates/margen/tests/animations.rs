//! The Animations engine in a window: CSS animations and transitions on the window's clock, which only `advance` moves.

use std::sync::{Arc, Mutex, Weak};

use margen::cssom::HtmlElementCssom;
use margen::cssom_view::ElementCssomView;
use margen::dom::{Element, EventListener};
use margen::html::HtmlElement;
use margen::web_animations::ElementWebAnimations;
use margen::{Engine, Window, WindowInit};

const RUNNING: &[Engine] = &[Engine::Style, Engine::Animations];
const FADE: &str = "<style>@keyframes fade { from { opacity: 0 } to { opacity: 1 } } #a { animation: fade 1s linear }</style><div id=a></div>";
const MOVE: &str = "<style>#a { margin-left: 0px; transition: margin-left 1s linear } #a.moved { margin-left: 100px }</style><div id=a></div>";

fn window(html: &str, engines: &[Engine]) -> Window {
    Window::new(WindowInit { html: Some(html.into()), width: 800, height: 600, engines: engines.to_vec(), ..Default::default() }).unwrap()
}

fn element(window: &Window, selector: &str) -> Element {
    window.document().query_selector(selector).unwrap().unwrap_or_else(|| panic!("no element matches {selector}"))
}

fn value(window: &Window, selector: &str, property: &str) -> String {
    window.get_computed_style(&element(window, selector), None).unwrap().get_property_value(property).unwrap()
}

/// Writes "type target" to the list for every event of `types` that reaches the document.
fn record(window: &Window, types: &[&str]) -> Arc<Mutex<Vec<String>>> {
    let heard = Arc::new(Mutex::new(Vec::new()));
    for name in types {
        let list = heard.clone();
        window
            .document()
            .add_event_listener(
                name,
                Some(&EventListener::new(move |event| {
                    let target = event.get_target().and_then(|t| Element::downcast(&t)).map(|e| e.id()).unwrap_or_default();
                    list.lock().unwrap().push(format!("{} {target}", event.type_()));
                })),
                None,
            )
            .unwrap();
    }
    heard
}

#[test]
fn a_css_animation_runs_on_the_windows_clock() {
    let w = window(FADE, RUNNING);
    assert!(w.has_engine(Engine::Animations));
    // It started with the window, at 0, and time stands still.
    assert_eq!(value(&w, "#a", "opacity"), "0");
    assert_eq!(value(&w, "#a", "opacity"), "0");
    w.advance(250.0).unwrap();
    assert_eq!(value(&w, "#a", "opacity"), "0.25");
    w.advance(500.0).unwrap();
    assert_eq!(value(&w, "#a", "opacity"), "0.75");
    w.advance(0.0).unwrap();
    assert_eq!(value(&w, "#a", "opacity"), "0.75");
    // Over, with no fill mode.
    w.advance(250.0).unwrap();
    assert_eq!(value(&w, "#a", "opacity"), "1");
}

#[test]
fn a_transition_starts_at_the_time_before_the_step() {
    let w = window(MOVE, RUNNING);
    w.advance(5000.0).unwrap();
    element(&w, "#a").set_class_name("moved").unwrap();
    // Nothing moves before the clock does.
    assert_eq!(value(&w, "#a", "margin-left"), "0px");
    w.advance(400.0).unwrap();
    assert_eq!(value(&w, "#a", "margin-left"), "40px");
    // Reversed half way, it goes back from where it is.
    element(&w, "#a").set_class_name("").unwrap();
    w.advance(200.0).unwrap();
    assert_eq!(value(&w, "#a", "margin-left"), "20px");
    w.advance(200.0).unwrap();
    assert_eq!(value(&w, "#a", "margin-left"), "0px");
}

#[test]
fn a_style_read_or_not_gives_the_same_transition() {
    for read in [false, true] {
        let w = window(MOVE, RUNNING);
        element(&w, "#a").set_class_name("moved").unwrap();
        if read {
            assert_eq!(value(&w, "#a", "margin-left"), "0px");
        }
        w.advance(250.0).unwrap();
        assert_eq!(value(&w, "#a", "margin-left"), "25px", "read before the step: {read}");
    }
}

#[test]
fn an_animated_size_moves_the_layout() {
    let html = "<!doctype html><style>body { margin: 0 } @keyframes grow { from { height: 0px } to { height: 100px } } \
        #a { animation: grow 1s linear } #b { height: 10px }</style><div id=a></div><div id=b></div>";
    for engines in [&[Engine::Style, Engine::Layout, Engine::Animations], &[Engine::Animations, Engine::Layout, Engine::Style]] {
        let w = window(html, engines);
        let (a, b) = (element(&w, "#a"), element(&w, "#b"));
        let measure = || (a.get_bounding_client_rect().unwrap().height(), b.get_bounding_client_rect().unwrap().y());
        assert_eq!(measure(), (0.0, 0.0));
        w.advance(250.0).unwrap();
        assert_eq!(measure(), (25.0, 25.0));
        w.advance(250.0).unwrap();
        assert_eq!(measure(), (50.0, 50.0));
        w.advance(1000.0).unwrap();
        assert_eq!(measure(), (0.0, 0.0));
    }
}

/// With the Layout engine the document has a render tree, and its styles are made with it.
#[test]
fn animations_run_in_a_window_with_layout() {
    let all = &[Engine::Style, Engine::Layout, Engine::Animations];
    // A page with sizes from every side: a transition, a transform, a flex container and a pseudo-element.
    let html = "<!doctype html><style>body { margin: 0 } .row { display: flex } #a { width: 100px; height: 10px; transition: width 1s linear } \
        #a.wide { width: 200px } #b { width: 10px; height: 10px } @keyframes go { to { transform: translateX(100px) } } #c { width: 10px; \
        animation: go 1s linear } #d::before { content: ''; display: block; height: 0px; transition: height 1s linear } #d.tall::before { height: 40px }\
        </style><div class=row><div id=a></div><div id=b></div></div><div id=c>c</div><div id=d></div>";
    // What is read, and when, changes nothing.
    for read in [false, true] {
        let w = window(html, all);
        let (a, b, c, d) = (element(&w, "#a"), element(&w, "#b"), element(&w, "#c"), element(&w, "#d"));
        let measure = || {
            let (a, b, c, d) = (a.get_bounding_client_rect(), b.get_bounding_client_rect(), c.get_bounding_client_rect(), d.get_bounding_client_rect());
            (a.unwrap().width(), b.unwrap().x(), c.unwrap().x(), d.unwrap().height())
        };
        if read {
            assert_eq!(measure(), (100.0, 100.0, 0.0, 0.0));
        }
        a.set_class_name("wide").unwrap();
        d.set_class_name("tall").unwrap();
        if read {
            assert_eq!(measure(), (100.0, 100.0, 0.0, 0.0), "the transitions start where the values were");
        }
        w.advance(250.0).unwrap();
        assert_eq!(measure(), (125.0, 125.0, 25.0, 10.0), "read before the step: {read}");
        w.advance(250.0).unwrap();
        assert_eq!(measure(), (150.0, 150.0, 50.0, 20.0));
        assert_eq!(value(&w, "#a", "width"), "150px");
        w.advance(1000.0).unwrap();
        assert_eq!(measure(), (200.0, 200.0, 0.0, 40.0));
    }
}

/// The first style read after a change is a style change event for the whole document, whichever element is read.
#[test]
fn a_style_read_starts_the_transitions_of_other_elements() {
    let page = "<style>#a { margin-left: 0px } #a.ready { margin-left: 100px } #a.go { margin-left: 200px; transition: margin-left 1s linear }</style>\
        <div id=a></div><p id=b></p>";
    for engines in [RUNNING, &[Engine::Style, Engine::Layout, Engine::Animations]] {
        let w = window(page, engines);
        w.advance(0.0).unwrap();
        let a = element(&w, "#a");
        a.set_attribute("class", "ready").unwrap();
        value(&w, "#b", "color");
        a.set_attribute("class", "go").unwrap();
        value(&w, "#b", "color");
        w.advance(0.0).unwrap();
        w.advance(500.0).unwrap();
        // Without the first read it would go from 0px, and without the second it would start with the step.
        assert_eq!(value(&w, "#a", "margin-left"), "150px");
    }
}

/// What an animation takes from the layout: the size of the box for a transform in percent that is blended as a matrix, and the
/// boxes for scroll and view timelines. Nothing is scrolled here, so a timeline is where it is with a scroll position of 0.
#[test]
fn animations_use_the_boxes_of_the_layout() {
    let page = "<!doctype html><style>
        @keyframes go { from { transform: translateX(50%) } to { transform: scale(1) translateX(100%) } }
        @keyframes grow { from { width: 100px } to { width: 200px } }
        #a { width: 200px; height: 10px; animation: go 1s linear }
        #box { overflow: hidden; height: 100px } #box div { height: 100px } #before { height: 50px }
        #scrolled { animation: grow 1s linear; animation-timeline: scroll() }
        #viewed { animation: grow 1s linear; animation-timeline: view() }</style>
        <div id=a></div><div id=box><p id=before style='margin: 0'></p><div id=viewed></div><div id=scrolled></div></div>";
    let w = window(page, &[Engine::Style, Engine::Layout, Engine::Animations]);
    w.advance(0.0).unwrap();
    w.advance(500.0).unwrap();
    assert_eq!(value(&w, "#a", "transform"), "matrix(1, 0, 0, 1, 150, 0)");
    assert_eq!(value(&w, "#scrolled", "width"), "100px");
    // The box is in view while the scroll position is between -50px (its top at the bottom of #box) and 150px (its bottom at the top).
    assert_eq!(value(&w, "#viewed", "width"), "125px");
    assert_eq!(element(&w, "#viewed").get_bounding_client_rect().unwrap().width(), 125.0);
}

/// Percentages of a transform are of the box: read in the middle of an animation, with the box changed under it.
#[test]
fn percentages_follow_the_size_of_the_box() {
    let all = &[Engine::Style, Engine::Layout, Engine::Animations];
    let page = "<!doctype html><style>body { margin: 0 } @keyframes slide { to { translate: 100% 50% } } @keyframes go { to { transform: translateX(100%) } }
        div { width: 200px; height: 100px } #a { animation: slide 1s linear } #b { animation: go 1s linear }</style><div id=a></div><div id=b></div>";
    let w = window(page, all);
    let place = |selector: &str| {
        let rect = element(&w, selector).get_bounding_client_rect().unwrap();
        (rect.x(), rect.y())
    };
    w.advance(500.0).unwrap();
    assert_eq!((place("#a"), place("#b")), ((100.0, 25.0), (100.0, 100.0)));
    // A percentage is the computed value of `translate`, and a number of pixels in the matrix of `transform`.
    assert_eq!(value(&w, "#a", "translate"), "50% 25%");
    assert_eq!(value(&w, "#b", "transform"), "matrix(1, 0, 0, 1, 100, 0)");
    for selector in ["#a", "#b"] {
        element(&w, selector).set_attribute("style", "width: 400px").unwrap();
    }
    w.advance(0.0).unwrap();
    assert_eq!((place("#a"), place("#b")), ((200.0, 25.0), (200.0, 100.0)));
    assert_eq!(value(&w, "#b", "transform"), "matrix(1, 0, 0, 1, 200, 0)");
}

/// A size without a number has no middle, unless `interpolate-size` asks for one; the boxes around it follow either way.
#[test]
fn automatic_sizes_switch_half_way() {
    let page = "<!doctype html><style>body { margin: 0 } #box { width: 400px } #inner { height: 80px }
        @keyframes open { from { height: 0px } to { height: auto } } @keyframes half { from { width: 25% } to { width: 75% } }
        #a { overflow: hidden; animation: open 1s linear } #b { height: 10px; animation: half 1s linear }</style>
        <div id=box><div id=a><div id=inner></div></div><div id=b></div></div>";
    let w = window(page, &[Engine::Style, Engine::Layout, Engine::Animations]);
    let measure = || {
        let b = element(&w, "#b").get_bounding_client_rect().unwrap();
        (element(&w, "#a").get_bounding_client_rect().unwrap().height(), b.y(), b.width())
    };
    assert_eq!(measure(), (0.0, 0.0, 100.0));
    w.advance(250.0).unwrap();
    assert_eq!(measure(), (0.0, 0.0, 150.0));
    assert_eq!(value(&w, "#b", "width"), "150px");
    w.advance(500.0).unwrap();
    assert_eq!(measure(), (80.0, 80.0, 250.0));
    assert_eq!(value(&w, "#a", "height"), "80px");
    // The percentage is of the box as it is now.
    element(&w, "#box").set_attribute("style", "width: 200px").unwrap();
    assert_eq!(measure(), (80.0, 80.0, 125.0));
}

/// A container query gives an element another style after a layout, and that change starts transitions as any other does.
#[test]
fn a_change_of_the_layout_starts_a_transition() {
    let page = "<!doctype html><style>body { margin: 0 } #box { width: 400px; container-type: inline-size } #a { height: 10px; transition: height 1s linear }
        @container (min-width: 500px) { #a { height: 50px } }</style><div id=box><div id=a></div></div>";
    for read in [false, true] {
        let w = window(page, &[Engine::Style, Engine::Layout, Engine::Animations]);
        let height = || element(&w, "#a").get_bounding_client_rect().unwrap().height();
        w.advance(0.0).unwrap();
        element(&w, "#box").set_attribute("style", "width: 600px").unwrap();
        if read {
            assert_eq!((height(), value(&w, "#a", "height")), (10.0, "10px".into()));
        }
        w.advance(250.0).unwrap();
        assert_eq!((height(), value(&w, "#a", "height")), (20.0, "20px".into()), "read before the step: {read}");
        w.advance(750.0).unwrap();
        assert_eq!(height(), 50.0);
    }
}

/// `timeline-scope` lets an element outside the box name its timeline, and `animation-range` cuts a part of it out. Both follow the
/// boxes when the layout changes.
#[test]
fn named_timelines_and_ranges_follow_the_boxes() {
    let page = "<!doctype html><style>body { margin: 0 } @keyframes grow { from { width: 0px } to { width: 200px } }
        #page { timeline-scope: --a } #box { overflow: hidden; height: 80px } #before { height: 40px } #after { height: 400px }
        #a { height: 20px; view-timeline: --a } #b, #c { height: 5px; animation: grow linear both; animation-timeline: --a }
        #c { animation-range: entry 0% cover 50% }</style>
        <div id=page><div id=box><div id=before></div><div id=a></div><div id=after></div></div><div id=b></div><div id=c></div></div>";
    let w = window(page, &[Engine::Style, Engine::Layout, Engine::Animations]);
    let widths = || ["#b", "#c"].map(|selector| element(&w, selector).get_bounding_client_rect().unwrap().width());
    let frame = || {
        w.advance(0.0).unwrap();
        w.advance(16.0).unwrap();
    };
    frame();
    assert_eq!(widths(), [80.0, 160.0]);
    element(&w, "#before").set_attribute("style", "height: 15px").unwrap();
    frame();
    assert_eq!(widths(), [130.0, 200.0]);
    // Without the scope the name means nothing here, and an animation without a timeline has no effect.
    element(&w, "#page").set_attribute("style", "timeline-scope: none").unwrap();
    frame();
    assert_eq!(value(&w, "#b", "width"), value(&w, "#page", "width"));
}

/// Scroll and view timelines follow the box that the program scrolls, at the next step of the clock as in a browser, and so do the
/// computed style and the boxes.
#[test]
fn timelines_follow_a_box_that_scrolls() {
    let page = "<!doctype html><style>body { margin: 0 } @keyframes grow { from { width: 0px } to { width: 200px } }
        #box { overflow: hidden; width: 300px; height: 100px } #before { height: 200px } #after { height: 250px }
        #a { height: 50px; animation: grow linear both; animation-timeline: view() }
        #b { height: 5px; animation: grow linear both; animation-timeline: --box } #page { timeline-scope: --box } #box { scroll-timeline: --box }</style>
        <div id=page><div id=box><div id=before></div><div id=a></div><div id=after></div></div><div id=b></div></div>";
    let w = window(page, &[Engine::Style, Engine::Layout, Engine::Animations]);
    let widths = || ["#a", "#b"].map(|selector| element(&w, selector).get_bounding_client_rect().unwrap().width());
    let scroll = |top: i32| {
        element(&w, "#box").set_scroll_top(top).unwrap();
        w.advance(16.0).unwrap();
    };
    w.advance(0.0).unwrap();
    // #a comes into view at 100 and has left at 250; #box scrolls as far as 400.
    scroll(100);
    assert_eq!(widths(), [0.0, 50.0]);
    scroll(175);
    assert_eq!((widths()[0], value(&w, "#a", "width"), value(&w, "#b", "width")), (100.0, "100px".into(), "87.5px".into()));
    // The program drives the same timelines through the web's API.
    let animation = element(&w, "#a").get_animations(None).unwrap().remove(0);
    assert_eq!(animation.current_time(), Some("50%".into()));
    animation.set_range_start("contain 0%").unwrap();
    animation.set_range_end("contain 100%").unwrap();
    // From 150, where all of #a shows, to 200, where its top is at the top of #box.
    scroll(160);
    assert_eq!(widths()[0], 40.0);
    // More content: the same position is less of the way.
    element(&w, "#after").set_attribute("style", "height: 650px").unwrap();
    scroll(200);
    assert_eq!(widths(), [200.0, 50.0]);
}

#[test]
fn an_animation_can_take_an_element_away_and_bring_it_back() {
    let all = &[Engine::Style, Engine::Layout, Engine::Animations];
    let w = window("<!doctype html><style>@keyframes come { from { display: none } to { display: flex } } #a { animation: come 1s linear }</style><div id=a>x</div>", all);
    let boxes = || element(&w, "#a").get_client_rects().unwrap().length();
    assert_eq!((value(&w, "#a", "display").as_str(), boxes()), ("none", 0));
    w.advance(500.0).unwrap();
    assert_eq!((value(&w, "#a", "display").as_str(), boxes()), ("flex", 1));
    w.advance(500.0).unwrap();
    assert_eq!((value(&w, "#a", "display").as_str(), boxes()), ("block", 1));
}

/// The animation layer is part of the library, and must not hold a value back in a window that has no clock.
#[test]
fn a_window_with_layout_alone_changes_at_once() {
    let w = window(
        "<!doctype html><style>@keyframes grow { from { height: 100px } } #a { height: 10px; transition: height 1s } #a.tall { height: 90px } \
         #b { height: 20px; animation: grow 1s }</style><div id=a></div><div id=b></div>",
        &[Engine::Style, Engine::Layout],
    );
    let (a, b) = (element(&w, "#a"), element(&w, "#b"));
    let heights = || (a.get_bounding_client_rect().unwrap().height(), b.get_bounding_client_rect().unwrap().height());
    assert_eq!(heights(), (10.0, 20.0));
    a.set_class_name("tall").unwrap();
    assert_eq!(heights(), (90.0, 20.0));
}

#[test]
fn events_are_dispatched_by_the_step_that_reaches_them() {
    let w = window(&format!("{FADE}<style>#b {{ animation: fade 100ms 3 }}</style><div id=b></div>"), RUNNING);
    let heard = record(&w, &["animationstart", "animationiteration", "animationend"]);
    let take = || std::mem::take(&mut *heard.lock().unwrap());
    assert!(take().is_empty());
    w.advance(0.0).unwrap();
    assert_eq!(take(), ["animationstart a", "animationstart b"]);
    w.advance(150.0).unwrap();
    assert_eq!(take(), ["animationiteration b"]);
    // One step is one frame: b ends in it, without the iteration it passed.
    w.advance(500.0).unwrap();
    assert_eq!(take(), ["animationend b"]);
    w.advance(500.0).unwrap();
    assert_eq!(take(), ["animationend a"]);
}

#[test]
fn a_pseudo_element_animates_and_ends_like_an_element() {
    let w = window(
        "<style>@keyframes fade { from { opacity: 0 } to { opacity: 1 } } #a::before { content: 'x'; animation: fade 1s linear }</style><div id=a></div>",
        RUNNING,
    );
    let heard = record(&w, &["animationend"]);
    let opacity = || w.get_computed_style(&element(&w, "#a"), Some("::before")).unwrap().get_property_value("opacity").unwrap();
    // Nothing read its style before: the window's own frames start it.
    w.advance(500.0).unwrap();
    assert_eq!(opacity(), "0.5");
    w.advance(500.0).unwrap();
    assert_eq!(*heard.lock().unwrap(), ["animationend a"]);
}

#[test]
fn without_the_engine_nothing_runs_and_advance_says_what_to_add() {
    for engines in [&[][..], &[Engine::Style]] {
        let error = window(FADE, engines).advance(10.0).unwrap_err();
        assert_eq!(error.name, "NotSupportedError");
        assert!(error.message.contains("Animations engine") && error.message.contains("MARGEN_ENGINE_ANIMATIONS"), "{}", error.message);
    }
    let w = window(FADE, &[Engine::Style]);
    assert!(!w.has_engine(Engine::Animations));
    // The properties are computed values, the element has the style without them.
    assert_eq!(value(&w, "#a", "opacity"), "1");
    assert_eq!(value(&w, "#a", "animation-name"), "fade");
    let w = window(MOVE, &[Engine::Style]);
    element(&w, "#a").set_class_name("moved").unwrap();
    assert_eq!(value(&w, "#a", "margin-left"), "100px");
}

#[test]
fn animations_need_style() {
    let error = Window::new(WindowInit { engines: vec![Engine::Animations], ..Default::default() }).err().unwrap();
    assert_eq!(error.name, "NotSupportedError");
    assert_eq!(error.message, "Animations needs Style: add MARGEN_ENGINE_STYLE to engines");
}

#[test]
fn a_time_that_makes_no_sense_is_refused_and_moves_nothing() {
    let w = window(FADE, RUNNING);
    w.advance(500.0).unwrap();
    assert_eq!(w.advance(-1.0).unwrap_err().name, "RangeError");
    for time in [f64::NAN, f64::INFINITY] {
        assert_eq!(w.advance(time).unwrap_err().name, "TypeError");
    }
    assert_eq!(value(&w, "#a", "opacity"), "0.5");
    // The clock itself stays a number.
    w.advance(1e308).unwrap();
    assert_eq!(w.advance(1e308).unwrap_err().name, "RangeError");
}

#[test]
fn a_listener_may_edit_and_let_go_of_the_window_but_not_advance_it() {
    let w = Arc::new(window(MOVE, RUNNING));
    let inner: Weak<Window> = Arc::downgrade(&w);
    let errors = Arc::new(Mutex::new(Vec::new()));
    let list = errors.clone();
    w.document()
        .add_event_listener(
            "transitionend",
            Some(&EventListener::new(move |event| {
                let window = inner.upgrade().unwrap();
                list.lock().unwrap().push(window.advance(10.0).unwrap_err().name);
                let target = event.get_target().and_then(|t| Element::downcast(&t)).unwrap();
                target.set_class_name("").unwrap(); // starts the way back
            })),
            None,
        )
        .unwrap();
    element(&w, "#a").set_class_name("moved").unwrap();
    w.advance(1000.0).unwrap();
    assert_eq!(*errors.lock().unwrap(), ["InvalidStateError"]);
    w.advance(100.0).unwrap();
    assert_eq!(value(&w, "#a", "margin-left"), "90px");
}

#[test]
fn each_window_has_a_clock_of_its_own() {
    let (one, two) = (window(FADE, RUNNING), window(FADE, RUNNING));
    one.advance(250.0).unwrap();
    two.advance(750.0).unwrap();
    assert_eq!((value(&one, "#a", "opacity"), value(&two, "#a", "opacity")), ("0.25".into(), "0.75".into()));
}

#[test]
fn a_long_animation_gives_the_same_values_every_time() {
    let run = || {
        let w = window(FADE, RUNNING);
        (0..60)
            .map(|_| {
                w.advance(1000.0 / 60.0).unwrap();
                value(&w, "#a", "opacity")
            })
            .collect::<Vec<_>>()
    };
    let first = run();
    assert_eq!(first, run());
    assert_eq!(first[59], "1");
}

#[test]
fn an_important_declaration_wins_over_an_animation() {
    let w = window(FADE, RUNNING);
    HtmlElement::downcast(&element(&w, "#a")).unwrap().style().set_property("opacity", "0.9", Some("important")).unwrap();
    w.advance(500.0).unwrap();
    assert_eq!(value(&w, "#a", "opacity"), "0.9");
}
