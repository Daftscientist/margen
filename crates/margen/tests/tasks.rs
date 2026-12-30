// SPDX-FileCopyrightText: 2026 Margen contributors
// SPDX-License-Identifier: MIT OR Apache-2.0

//! The waiting tasks of a window: `Window::run_tasks` calls the observers and dispatches the events that the engine leaves for
//! later, and so do `advance`, `loaded` and `poll_loaded`.
//!
//! The tests take turns, because some of them read the counters of live objects, which count for the whole program.

use std::sync::{Arc, Mutex, MutexGuard, Once, Weak};

use margen::cssom_view::HtmlElementCssomView;
use margen::dom::{Document, Element, EventListener, EventTarget, MutationObserver, MutationObserverInit, MutationRecord, Node};
use margen::html::{DomImplementationHtml, ElementHtml, HtmlInputElement, HtmlTextAreaElement};
use margen::loader::{hook, Response};
use margen::web_animations::{ElementWebAnimations, F64orKeyframeAnimationOptions, Keyframe, KeyframeProperty};
use margen::{sys, DomException, Engine, Load, Window, WindowInit};
use margen_abi::testing;

static TURN: Mutex<()> = Mutex::new(());
static COUNTING: Once = Once::new();

fn turn() -> MutexGuard<'static, ()> {
    let guard = TURN.lock().unwrap_or_else(|poisoned| poisoned.into_inner());
    COUNTING.call_once(testing::enable);
    guard
}

fn window(html: &str, engines: &[Engine]) -> Window {
    Window::new(WindowInit { html: Some(html.into()), engines: engines.to_vec(), ..Default::default() }).unwrap()
}

fn element(document: &Document, selector: &str) -> Element {
    document.query_selector(selector).unwrap().unwrap_or_else(|| panic!("no element matches {selector}"))
}

type Log = Arc<Mutex<Vec<String>>>;

fn entries(log: &Log) -> Vec<String> {
    std::mem::take(&mut *log.lock().unwrap())
}

fn children() -> MutationObserverInit {
    MutationObserverInit { child_list: true, subtree: true, ..Default::default() }
}

/// Observes the children of `target` and its descendants, and writes `name` and the number of records of each delivery.
fn observe(document: &Document, target: &Node, name: &'static str, log: &Log) -> MutationObserver {
    let log = log.clone();
    let observer = MutationObserver::new(document, move |records: &[MutationRecord], _: &MutationObserver| {
        log.lock().unwrap().push(format!("{name} {}", records.len()));
    })
    .unwrap();
    observer.observe(target, Some(&children())).unwrap();
    observer
}

/// Writes the type of each event of `types` that `target` hears.
fn listen(target: &EventTarget, types: &[&str], log: &Log) {
    for name in types {
        let log = log.clone();
        target.add_event_listener(name, Some(&EventListener::new(move |event| log.lock().unwrap().push(event.type_()))), None).unwrap();
    }
}

fn append(document: &Document, parent: &Node, tag: &str) -> Element {
    let child = document.create_element(tag, None).unwrap();
    parent.append_child(&child).unwrap();
    child
}

fn is_invalid_state<T: std::fmt::Debug>(result: Result<T, DomException>) {
    assert_eq!(result.unwrap_err().name, "InvalidStateError");
}

#[test]
fn an_observer_is_called_once_with_every_record() {
    let _turn = turn();
    let window = window("<body>", &[]);
    let document = window.document();
    let body = element(&document, "body");
    let log = Log::default();
    let _observer = observe(&document, &body, "body", &log);
    append(&document, &body, "p");
    append(&document, &body, "p");
    assert!(entries(&log).is_empty(), "nothing is delivered before the program asks");
    assert!(window.run_tasks().unwrap());
    assert_eq!(entries(&log), ["body 2"]);
    assert!(!window.run_tasks().unwrap(), "nothing waits any more");
    assert!(entries(&log).is_empty());
}

#[test]
fn records_that_were_taken_are_not_delivered() {
    let _turn = turn();
    let window = window("<body>", &[]);
    let document = window.document();
    let body = element(&document, "body");
    let log = Log::default();
    let observer = observe(&document, &body, "body", &log);
    append(&document, &body, "p");
    assert_eq!(observer.take_records().unwrap().len(), 1);
    window.run_tasks().unwrap();
    assert!(entries(&log).is_empty());
}

#[test]
fn records_and_slotchange_come_before_events_that_waited_longer() {
    let _turn = turn();
    let window = window("<details id=d></details><div id=host><template shadowrootmode=open><slot></slot></template></div>", &[]);
    let document = window.document();
    let (details, host) = (element(&document, "#d"), element(&document, "#host"));
    let log = Log::default();
    window.run_tasks().unwrap(); // the slot was assigned nodes by the parser
    listen(&details, &["toggle"], &log);
    let root = host.shadow_root().expect("the parser made a shadow tree");
    listen(&root, &["slotchange"], &log);
    let _observer = observe(&document, &host, "host", &log);
    details.set_attribute("open", "").unwrap();
    append(&document, &host, "p");
    assert!(window.run_tasks().unwrap());
    assert_eq!(entries(&log), ["host 1", "slotchange", "toggle"]);
}

#[test]
fn microtasks_run_after_each_task_and_tasks_queued_meanwhile_wait() {
    let _turn = turn();
    let window = window("<details id=a></details><details id=b></details><details id=c></details><p></p>", &[]);
    let document = window.document();
    let paragraph = element(&document, "p");
    let log = Log::default();
    let _observer = observe(&document, &paragraph, "p", &log);
    for id in ["a", "b", "c"] {
        let details = element(&document, &format!("#{id}"));
        let (log, document) = (log.clone(), document.clone());
        details
            .clone()
            .add_event_listener(
                "toggle",
                Some(&EventListener::new(move |event| {
                    let target = Element::downcast(&event.get_target().unwrap()).unwrap();
                    log.lock().unwrap().push(target.id());
                    append(&document, &element(&document, "p"), "b");
                    if target.id() == "a" {
                        element(&document, "#c").set_attribute("open", "").unwrap();
                    }
                })),
                None,
            )
            .unwrap();
    }
    element(&document, "#a").set_attribute("open", "").unwrap();
    element(&document, "#b").set_attribute("open", "").unwrap();
    assert!(window.run_tasks().unwrap());
    assert_eq!(entries(&log), ["a", "p 1", "b", "p 1"]);
    assert!(window.run_tasks().unwrap());
    assert_eq!(entries(&log), ["c", "p 1"]);
    assert!(!window.run_tasks().unwrap());
}

#[test]
fn a_callback_may_use_the_window_but_not_run_its_tasks() {
    let _turn = turn();
    let window = window("<details></details><p></p>", &[Engine::Style, Engine::Animations]);
    let document = window.document();
    let (details, paragraph) = (element(&document, "details"), element(&document, "p"));
    let log = Log::default();
    listen(&details, &["toggle"], &log);
    let seen = Arc::new(Mutex::new(0));
    {
        // The closure is owned by the document, so it holds the window through an Arc that the test can let go of.
        let (window, seen, details, log) = (window.clone(), seen.clone(), details.clone(), log.clone());
        paragraph
            .add_event_listener(
                "ask",
                Some(&EventListener::new(move |_| {
                    details.set_attribute("open", "").unwrap();
                    is_invalid_state(window.run_tasks());
                    is_invalid_state(window.advance(10.0));
                    // These may be called here, and leave the tasks alone.
                    window.loaded().unwrap();
                    assert!(window.poll_loaded().unwrap());
                    assert!(log.lock().unwrap().is_empty(), "no task ran in the middle of dispatch_event");
                    assert_eq!(window.inner_width(), 1280);
                    *seen.lock().unwrap() += 1;
                })),
                None,
            )
            .unwrap();
    }
    let ask = margen::dom::Event::new("ask", None).unwrap();
    paragraph.dispatch_event(&ask).unwrap();
    assert_eq!(*seen.lock().unwrap(), 1);
    assert!(window.run_tasks().unwrap());
    assert_eq!(entries(&log), ["toggle"]);
}

/// Starts an animation of `target` that runs for a second, so that every frame has something to do.
fn animate(target: &Element) {
    let keyframe = |value: &str| Keyframe {
        properties: Some(vec![KeyframeProperty { name: "opacity".into(), value: value.into() }]),
        ..Default::default()
    };
    target.animate(&[keyframe("0"), keyframe("1")], Some(&F64orKeyframeAnimationOptions::F64(1000.0))).unwrap();
}

/// A frame of an animated page runs the microtasks, and the first round of loading has a frame. Neither may call an observer
/// or fire slotchange in the middle of the call whose listener asks for it.
#[test]
fn no_frame_runs_microtasks_in_a_callback() {
    let _turn = turn();
    let answer = || Load::new(hook::from_fn(|_| Ok(Response::ok("text/css", "p { width: 70px }"))));
    let animated = vec![Engine::Style, Engine::Animations];
    let loading = vec![Engine::Style, Engine::Animations, Engine::Load(answer())];
    // A page with a style sheet on its way has its first frame when the sheet has arrived, here inside the listener.
    for (engines, sheet, starts) in [(animated, "", true), (loading.clone(), "", true), (loading, "<link rel=stylesheet href=a.css>", false)] {
        let html = format!("{sheet}<p></p><details></details><div id=host><template shadowrootmode=open><slot></slot></template></div>");
        let base_url = Some("https://example.com/".into());
        let window = Window::new(WindowInit { html: Some(html), base_url, engines, ..Default::default() }).unwrap();
        let document = window.document();
        let (paragraph, details, host) = (element(&document, "p"), element(&document, "details"), element(&document, "#host"));
        window.run_tasks().unwrap(); // the slot was assigned nodes by the parser
        animate(&paragraph);
        if starts {
            window.advance(0.0).unwrap();
        }
        let log = Log::default();
        let _observer = observe(&document, &host, "host", &log);
        listen(&host.shadow_root().unwrap(), &["slotchange"], &log);
        listen(&details, &["toggle"], &log);
        {
            let (window, document, log) = (window.clone(), document.clone(), log.clone());
            paragraph
                .add_event_listener(
                    "ask",
                    Some(&EventListener::new(move |_| {
                        append(&document, &host, "b");
                        details.set_attribute("open", "").unwrap();
                        is_invalid_state(window.advance(10.0));
                        is_invalid_state(window.advance(0.0));
                        window.loaded().unwrap();
                        assert!(window.poll_loaded().unwrap());
                        log.lock().unwrap().push("end of the listener".into());
                    })),
                    None,
                )
                .unwrap();
        }
        paragraph.dispatch_event(&margen::dom::Event::new("ask", None).unwrap()).unwrap();
        assert_eq!(entries(&log), ["end of the listener"], "nothing ran in the middle of dispatch_event ({sheet:?})");
        window.advance(10.0).unwrap();
        assert_eq!(entries(&log), ["host 1", "slotchange", "toggle"]);
        let opacity = window.get_computed_style(&paragraph, None).unwrap().get_property_value("opacity").unwrap();
        assert_eq!(opacity, "0.01", "the clock moved by the last advance only ({sheet:?})");
    }
}

#[test]
fn what_advance_calls_cannot_call_advance() {
    let _turn = turn();
    let style = "<style>@keyframes fade { from { opacity: 0 } } p.in { animation: fade 1s }</style>";
    let window = window(&format!("{style}<p></p><details id=before></details><details id=after></details>"), &[Engine::Style, Engine::Animations]);
    let document = window.document();
    let log = Log::default();
    for (selector, event) in [("#before", "toggle"), ("p", "animationstart"), ("#after", "toggle")] {
        let (window, document, log) = (window.clone(), document.clone(), log.clone());
        element(&document.clone(), selector)
            .add_event_listener(
                event,
                Some(&EventListener::new(move |_| {
                    log.lock().unwrap().push(format!("{selector} {}", window.advance(10.0).unwrap_err().name));
                    if event == "animationstart" {
                        element(&document, "#after").set_attribute("open", "").unwrap();
                    }
                })),
                None,
            )
            .unwrap();
    }
    element(&document, "p").set_class_name("in").unwrap();
    element(&document, "#before").set_attribute("open", "").unwrap();
    window.advance(100.0).unwrap();
    // The tasks before the frame, the frame's own events, and the tasks after it.
    assert_eq!(entries(&log), ["#before InvalidStateError", "p InvalidStateError", "#after InvalidStateError"]);
}

#[test]
fn a_batch_may_run_tasks() {
    let _turn = turn();
    let window = window("<details></details>", &[]);
    let log = Log::default();
    listen(&element(&window.document(), "details"), &["toggle"], &log);
    let ran = window
        .batch(|document| {
            element(document, "details").set_attribute("open", "").unwrap();
            window.run_tasks().unwrap()
        })
        .unwrap();
    assert!(ran);
    assert_eq!(entries(&log), ["toggle"]);
}

#[test]
fn advance_runs_tasks_before_and_after_the_frame() {
    let _turn = turn();
    let style = "<style>p { transition: opacity 1s } p.out { opacity: 0 }</style>";
    let window = window(&format!("{style}<p></p><details id=a></details><details id=b></details>"), &[Engine::Style, Engine::Animations]);
    let document = window.document();
    let log = Log::default();
    listen(&document, &["transitionend"], &log);
    for id in ["#a", "#b"] {
        let log = log.clone();
        element(&document, id)
            .add_event_listener(
                "toggle",
                Some(&EventListener::new(move |event| log.lock().unwrap().push(Element::downcast(&event.get_target().unwrap()).unwrap().id()))),
                None,
            )
            .unwrap();
    }
    window.advance(0.0).unwrap();
    let paragraph = element(&document, "p");
    paragraph.set_class_name("out").unwrap();
    window.advance(0.0).unwrap();
    let after = document.clone();
    paragraph
        .add_event_listener("transitionend", Some(&EventListener::new(move |_| element(&after, "#b").set_attribute("open", "").unwrap())), None)
        .unwrap();
    element(&document, "#a").set_attribute("open", "").unwrap();
    window.advance(2000.0).unwrap();
    assert_eq!(entries(&log), ["a", "transitionend", "b"]);
    assert!(!window.run_tasks().unwrap());
}

#[test]
fn loading_runs_tasks_and_a_page_whose_tasks_go_on_is_loaded_all_the_same() {
    let _turn = turn();
    let load = || Load::new(hook::from_fn(|_| Ok(Response::ok("text/css", "p { width: 70px }"))));
    for engines in [vec![], vec![Engine::Style, Engine::Load(load())]] {
        let window = window("<link rel=stylesheet href=data:text/css,p><details></details>", &engines);
        let document = window.document();
        let details = element(&document, "details");
        let turns = Arc::new(Mutex::new(0));
        let count = turns.clone();
        details
            .add_event_listener(
                "toggle",
                Some(&EventListener::new(move |event| {
                    let details = Element::downcast(&event.get_target().unwrap()).unwrap();
                    *count.lock().unwrap() += 1;
                    // Asks for the next event, and so on for ever.
                    details.toggle_attribute("open", None).unwrap();
                })),
                None,
            )
            .unwrap();
        details.set_attribute("open", "").unwrap();
        window.loaded().unwrap();
        let after_loaded = *turns.lock().unwrap();
        assert!(after_loaded >= 1);
        window.poll_loaded().unwrap();
        assert!(*turns.lock().unwrap() > after_loaded);
    }
}

#[test]
fn documents_made_from_the_windows_belong_to_it() {
    let _turn = turn();
    let window = window("<body>", &[]);
    let document = window.document();
    let made: Vec<Document> = (0..8).map(|_| Document::clone(&document.implementation().create_html_document(Some("made")).unwrap())).collect();
    let log = Log::default();
    let names = ["0", "1", "2", "3", "4", "5", "6", "7"];
    // Changed in another order than they were made in.
    let _observers: Vec<_> = made.iter().zip(names).map(|(made, name)| observe(&document, &element(made, "body"), name, &log)).collect();
    let _own = observe(&document, &element(&document, "body"), "own", &log);
    for made in made.iter().rev() {
        append(made, &element(made, "body"), "p");
    }
    append(&document, &element(&document, "body"), "p");
    assert!(window.run_tasks().unwrap());
    assert_eq!(
        entries(&log),
        ["0 1", "1 1", "2 1", "3 1", "4 1", "5 1", "6 1", "7 1", "own 1"],
        "all in one queue, where observers are called in the order in which they were made"
    );
}

#[test]
fn a_window_runs_its_own_tasks_only() {
    let _turn = turn();
    // Two pages of one site, which share an event loop in a browser.
    let page = || {
        Window::new(WindowInit {
            html: Some("<details></details>".into()),
            base_url: Some("https://example.com/".into()),
            engines: vec![Engine::Style, Engine::Load(Load::new(hook::from_fn(|_| Ok(Response::with_status(404, "")))))],
            ..Default::default()
        })
        .unwrap()
    };
    let (first, second) = (page(), page());
    let (first_log, second_log) = (Log::default(), Log::default());
    for (window, log) in [(&first, &first_log), (&second, &second_log)] {
        let details = element(&window.document(), "details");
        listen(&details, &["toggle"], log);
        details.set_attribute("open", "").unwrap();
    }
    first.run_tasks().unwrap();
    assert_eq!(entries(&first_log), ["toggle"]);
    assert!(entries(&second_log).is_empty());
    drop(first);
    assert!(second.run_tasks().unwrap(), "closing one window drops nothing of another");
    assert_eq!(entries(&second_log), ["toggle"]);
}

/// Everything that can wait at once: records, a slot, a toggle and a select event, also in documents made from the window's.
fn fill(window: &Window, log: &Log) -> Weak<Mutex<Vec<String>>> {
    let document = window.document();
    let made = Document::clone(&document.implementation().create_html_document(None).unwrap());
    for document in [&document, &made] {
        let body = element(document, "body");
        body.set_inner_html("<details></details><textarea>text</textarea><div id=place></div>").unwrap();
        let host = "<div id=host><template shadowrootmode=open><slot></slot></template></div>";
        element(document, "#place").set_html_unsafe(host).unwrap();
        let host = element(document, "#host");
        assert!(host.shadow_root().is_some());
        observe(&window.document(), &body, "body", log);
        listen(&body, &["toggle", "select"], log);
        element(document, "details").set_attribute("open", "").unwrap();
        HtmlTextAreaElement::downcast(&element(document, "textarea")).unwrap().select().unwrap();
        append(document, &host, "p");
        host.remove().unwrap();
    }
    Arc::downgrade(log)
}

#[test]
fn closing_a_window_drops_what_waits() {
    let _turn = turn();
    let before = testing::live_objects();
    for run_first in [false, true] {
        let log = Log::default();
        let window = window("<body>", &[Engine::Style, Engine::Animations]);
        let held = fill(&window, &log);
        if run_first {
            window.run_tasks().unwrap();
            assert!(!entries(&log).is_empty());
            fill(&window, &log);
        }
        drop(window);
        assert!(entries(&log).is_empty(), "nothing runs when a window closes");
        drop(log);
        assert!(held.upgrade().is_none(), "the callbacks are freed");
        assert_eq!(testing::live_objects(), before, "a closed window leaves nothing behind (run first: {run_first})");
    }
}

#[test]
fn closing_a_window_calls_no_observer_of_another_window() {
    let _turn = turn();
    let before = testing::live_objects();
    {
        let log = Log::default();
        let (watched, watching) = (window("<body>", &[]), window("<body>", &[]));
        let body = element(&watched.document(), "body");
        let observer = observe(&watching.document(), &body, "other", &log);
        append(&watched.document(), &body, "p");
        drop(watched);
        assert!(entries(&log).is_empty(), "nothing runs when a window closes");
        assert!(watching.run_tasks().unwrap(), "the records wait in the window that asked for them");
        assert_eq!(entries(&log), ["other 1"]);
        drop(observer);
    }
    assert_eq!(testing::live_objects(), before);
}

/// Documents that two windows of one site made have an origin, by which WebKit would give them one loop.
#[test]
fn documents_made_in_windows_of_one_site_keep_their_tasks_apart() {
    let _turn = turn();
    let page = || Window::new(WindowInit { html: Some("<body>".into()), base_url: Some("https://example.com/".into()), ..Default::default() }).unwrap();
    let (first, second) = (page(), page());
    let (first_log, second_log) = (Log::default(), Log::default());
    let mut kept = Vec::new();
    for (window, log) in [(&first, &first_log), (&second, &second_log)] {
        let made = Document::clone(&window.document().implementation().create_html_document(None).unwrap());
        let body = element(&made, "body");
        kept.push(observe(&window.document(), &body, "made", log));
        append(&made, &body, "p");
        kept.push(observe(&made, &body, "own", log));
    }
    first.run_tasks().unwrap();
    assert_eq!(entries(&first_log), ["made 1"]);
    assert!(entries(&second_log).is_empty(), "the other window's tasks wait");
    drop(first);
    second.run_tasks().unwrap();
    assert_eq!(entries(&second_log), ["made 1"]);
}

#[test]
fn a_document_that_outlives_its_window_queues_nothing() {
    let _turn = turn();
    let before = testing::live_objects();
    {
        let document = window("<details></details>", &[]).document();
        let log = Log::default();
        let observer = observe(&document, &document, "document", &log);
        element(&document, "details").set_attribute("open", "").unwrap();
        append(&document, &element(&document, "body"), "p");
        assert_eq!(observer.take_records().unwrap().len(), 1, "records can still be taken");
        append(&document, &element(&document, "body"), "p");
    }
    assert_eq!(testing::live_objects(), before);
}

/// A browser shows the options of a `<datalist>` when the field that has it is focused, or gets it while it is. A window has no
/// page to show them in, and once asked it all the same: a null pointer, which ended the program.
#[test]
fn a_focused_field_with_a_datalist_has_nobody_to_show_the_options() {
    let _turn = turn();
    let datalist = "<datalist id=options><option>one</option><option>2</option></datalist>";
    let engines = [Engine::Style, Engine::Layout, Engine::Animations];
    for kind in ["text", "search", "tel", "url", "email", "password", "number"] {
        // The parser meets the field first, so a task tells it of its list.
        let page = window(&format!("<input type={kind} list=options>{datalist}"), &engines);
        let field = HtmlInputElement::downcast(&element(&page.document(), "input")).unwrap();
        assert!(field.offset_width().unwrap() > 0, "{kind}");
        field.focus(None).unwrap();
        page.run_tasks().unwrap();
        page.advance(16.0).unwrap();
        assert!(!field.matches(":open").unwrap(), "{kind}: nothing is shown");

        // Without a task: the attribute comes when the field is focused.
        let page = window(&format!("<input type={kind}>{datalist}"), &engines);
        let field = HtmlInputElement::downcast(&element(&page.document(), "input")).unwrap();
        assert!(field.offset_width().unwrap() > 0, "{kind}");
        field.focus(None).unwrap();
        field.set_attribute("list", "options").unwrap();
        assert!(!field.matches(":open").unwrap(), "{kind}: nothing is shown");
        page.run_tasks().unwrap();
    }
}

/// A call that runs the tasks of a window, through its C function: the caller holds no reference of its own.
type RunsTasks = fn(*mut sys::margen_window) -> Result<(), DomException>;

#[test]
fn a_callback_may_close_the_window_while_its_tasks_run() {
    let _turn = turn();
    let before = testing::live_objects();
    let calls: [RunsTasks; 3] = [
        // SAFETY (of all three): `only` holds the window until a listener takes it, and the call keeps it from then on.
        |window| margen::runtime::check(unsafe { sys::margen_window_run_tasks(window, &mut false) }),
        |window| margen::runtime::check(unsafe { sys::margen_window_advance(window, 10.0) }),
        |window| margen::runtime::check(unsafe { sys::margen_window_loaded(window) }),
    ];
    for call in calls {
        let log = Log::default();
        let only = Arc::new(Mutex::new(Some(window("<details id=a></details><details id=b></details>", &[Engine::Style, Engine::Animations]))));
        let raw = {
            let guard = only.lock().unwrap();
            let window = guard.as_ref().unwrap();
            for id in ["#a", "#b"] {
                let (only, log) = (only.clone(), log.clone());
                let details = element(&window.document(), id);
                details
                    .add_event_listener(
                        "toggle",
                        Some(&EventListener::new(move |_| {
                            // The first of the two releases the last reference that the program has.
                            let closed = only.lock().unwrap().take().is_some();
                            log.lock().unwrap().push(format!("closed {closed}"));
                        })),
                        None,
                    )
                    .unwrap();
                details.set_attribute("open", "").unwrap();
            }
            window.as_raw()
        };
        call(raw).unwrap();
        assert_eq!(entries(&log), ["closed true", "closed false"], "the call ends as it would have");
        assert!(only.lock().unwrap().is_none());
        assert_eq!(testing::live_objects(), before, "the window went when the call was done");
    }
}
