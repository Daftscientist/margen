// SPDX-FileCopyrightText: 2026 Margen contributors
// SPDX-License-Identifier: MIT OR Apache-2.0

//! `Window::match_media` and `Window::resize_to`: media queries measured against the window, and told when it changes.
//!
//! The tests take turns, because one of them reads the counter of live objects, which counts for the whole program.

use std::sync::{Arc, Mutex, MutexGuard, Once};

use margen::cssom::{MediaQueryList, MediaQueryListEvent};
use margen::cssom_view::ElementCssomView;
use margen::dom::EventListener;
use margen::{Engine, Window, WindowInit};
use margen_abi::testing;

static TURN: Mutex<()> = Mutex::new(());
static COUNTING: Once = Once::new();

fn turn() -> MutexGuard<'static, ()> {
    let guard = TURN.lock().unwrap_or_else(|poisoned| poisoned.into_inner());
    COUNTING.call_once(testing::enable);
    guard
}

fn window(html: &str, engines: &[Engine]) -> Window {
    Window::new(WindowInit { html: Some(html.into()), width: 1000, height: 500, engines: engines.to_vec(), ..Default::default() }).unwrap()
}

type Log = Arc<Mutex<Vec<String>>>;

/// Writes `name`, and what the event says about the query, each time the answer changes.
fn listen(list: &MediaQueryList, name: &'static str, log: &Log) {
    let log = log.clone();
    let listener = EventListener::new(move |event| {
        let event = MediaQueryListEvent::downcast(event).expect("a MediaQueryListEvent");
        log.lock().unwrap().push(format!("{name} {} {}", event.media(), event.matches()));
    });
    list.add_event_listener("change", Some(&listener), None).unwrap();
}

fn entries(log: &Log) -> Vec<String> {
    std::mem::take(&mut *log.lock().unwrap())
}

#[test]
fn a_list_answers_for_the_window() {
    let _turn = turn();
    let window = window("", &[Engine::Style]);
    for (query, media, matches) in [
        ("(min-width: 1000px)", "(min-width: 1000px)", true),
        ("(max-width:999px)", "(max-width: 999px)", false),
        ("screen and (orientation: landscape)", "screen and (orientation: landscape)", true),
        ("print", "print", false),
        ("(prefers-color-scheme: light)", "(prefers-color-scheme: light)", true),
        ("", "", true),
        ("&&", "not all", false),
    ] {
        let list = window.match_media(query).unwrap();
        assert_eq!(list.matches(), matches, "{query}");
        assert_eq!(list.media(), media, "{query}");
    }
}

#[test]
fn a_change_is_told_once_and_styles_and_geometry_follow() {
    let _turn = turn();
    let page = "<!doctype html><style>body { margin: 0 } div { width: 50% } @media (max-width: 600px) { div { width: 100% } }</style><div>x</div>";
    let window = window(page, &[Engine::Style, Engine::Layout]);
    let div = window.document().query_selector("div").unwrap().unwrap();
    assert_eq!(div.get_bounding_client_rect().unwrap().width(), 500.0);
    let log = Log::default();
    let narrow = window.match_media("(max-width: 600px)").unwrap();
    listen(&narrow, "narrow", &log);
    window.resize_to(800, 500).unwrap();
    assert!(entries(&log).is_empty(), "the answer is the same");
    assert_eq!(div.get_bounding_client_rect().unwrap().width(), 400.0);
    window.resize_to(300, 400).unwrap();
    assert_eq!(entries(&log), ["narrow (max-width: 600px) true"]);
    assert!(narrow.matches());
    assert_eq!((window.inner_width(), window.inner_height()), (300, 400));
    assert_eq!(div.get_bounding_client_rect().unwrap().width(), 300.0);
    window.resize_to(300, 400).unwrap();
    assert!(entries(&log).is_empty());
    window.resize_to(1000, 400).unwrap();
    assert_eq!(entries(&log), ["narrow (max-width: 600px) false"]);
}

#[test]
fn the_window_keeps_a_list_that_has_a_listener() {
    let _turn = turn();
    let before = testing::live_objects();
    {
        let log = Log::default();
        let window = window("", &[Engine::Style]);
        listen(&window.match_media("(max-width: 600px)").unwrap(), "first", &log);
        // The next lists throw out only those that nobody listens to.
        for _ in 0..3 {
            window.match_media("print").unwrap();
        }
        listen(&window.match_media("(max-width: 600px)").unwrap(), "second", &log);
        window.resize_to(500, 500).unwrap();
        assert_eq!(entries(&log), ["first (max-width: 600px) true", "second (max-width: 600px) true"], "in the order they were made");
        drop(window);
        assert_eq!(Arc::strong_count(&log), 1, "the listeners go with the window");
    }
    assert_eq!(testing::live_objects(), before);
}

#[test]
fn a_layout_that_was_read_before_follows_the_new_size() {
    let _turn = turn();
    let html = "<style>body { margin: 0 } #row { display: flex } #row > * { flex: 1 } @media (max-width: 600px) { #row { flex-direction: column } }</style>\
        <div id=row><p id=a>a</p><p id=b>b</p></div><div id=tall style='height: 50vh'></div>";
    let window = window(html, &[Engine::Style, Engine::Layout]);
    let sizes = || {
        let rect = |id| window.document().query_selector(id).unwrap().unwrap().get_bounding_client_rect().unwrap();
        (rect("#a").width(), rect("#b").x(), rect("#tall").height())
    };
    assert_eq!(sizes(), (500.0, 500.0, 250.0));
    window.resize_to(800, 400).unwrap();
    assert_eq!(sizes(), (400.0, 400.0, 200.0));
    window.resize_to(300, 600).unwrap();
    assert_eq!(sizes(), (300.0, 0.0, 300.0), "the media query has made the row a column");
}

#[test]
fn a_list_that_outlives_its_window_still_answers() {
    let _turn = turn();
    let before = testing::live_objects();
    {
        let list = window("", &[Engine::Style]).match_media("(min-width: 1000px)").unwrap();
        assert!(list.matches());
    }
    assert_eq!(testing::live_objects(), before);
}

#[test]
fn a_listener_may_resize_the_window_again() {
    let _turn = turn();
    let window = window("", &[Engine::Style]);
    let log = Log::default();
    let list = window.match_media("(max-width: 600px)").unwrap();
    listen(&list, "narrow", &log);
    {
        let handle = Mutex::new(Some(window.clone()));
        list.add_event_listener(
            "change",
            Some(&EventListener::new(move |_| {
                // Taken first: the listener is called again during resize_to, and must not find the lock held.
                let window = handle.lock().unwrap().take();
                if let Some(window) = window {
                    window.resize_to(1000, 500).unwrap();
                }
            })),
            None,
        )
        .unwrap();
    }
    window.resize_to(300, 500).unwrap();
    assert_eq!(window.inner_width(), 1000);
    assert!(!list.matches());
    assert_eq!(entries(&log), ["narrow (max-width: 600px) true", "narrow (max-width: 600px) false"]);
}

#[test]
fn what_cannot_be_measured_fails() {
    let _turn = turn();
    let window = window("", &[]);
    assert_eq!(window.match_media("print").err().unwrap().name, "NotSupportedError");
    assert_eq!(window.resize_to(0, 100).unwrap_err().name, "RangeError");
    assert_eq!(window.resize_to(100, 0).unwrap_err().name, "RangeError");
    window.resize_to(10, 20).unwrap();
    assert_eq!(window.inner_width(), 10);
}
