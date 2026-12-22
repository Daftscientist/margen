//! Any thread can use any object: calls from many threads on one document, callbacks on the thread whose call caused
//! them, references dropped on other threads, and what a call costs on and off the document thread.
//!
//! The tests share one engine and one process, so they take turns where they read the process-wide test counters.

use margen::dom::{Document, Element, Event, EventListener, Node};
use margen::{Engine, Window, WindowInit};
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::{Arc, Mutex, MutexGuard, Once};
use std::thread::{self, ThreadId};
use std::time::Instant;

static TURN: Mutex<()> = Mutex::new(());
static COUNTING: Once = Once::new();

fn turn() -> MutexGuard<'static, ()> {
    let guard = TURN.lock().unwrap_or_else(|poisoned| poisoned.into_inner());
    COUNTING.call_once(margen_abi::testing::enable);
    guard
}

fn window(html: &str) -> Window {
    Window::new(WindowInit { html: Some(html.into()), engines: vec![Engine::Style], ..Default::default() }).unwrap()
}

#[test]
fn windows_and_handles_are_send_and_sync() {
    fn is_send_and_sync<T: Send + Sync>() {}
    is_send_and_sync::<Window>();
    is_send_and_sync::<Document>();
    is_send_and_sync::<Element>();
    is_send_and_sync::<Node>();
    is_send_and_sync::<Event>();
    is_send_and_sync::<EventListener>();
    is_send_and_sync::<margen::cssom::CssStyleDeclaration>();
}

#[test]
fn many_threads_build_one_document() {
    let _turn = turn();
    let window = window("<main id=root></main>");
    let document = window.document();
    let root = document.query_selector("#root").unwrap().unwrap();
    let workers: Vec<_> = (0..8)
        .map(|n| {
            let (document, root) = (document.clone(), root.clone());
            thread::spawn(move || {
                for i in 0..40 {
                    let item = document.create_element("li", None).unwrap();
                    item.set_attribute("id", &format!("item-{n}-{i}")).unwrap();
                    item.set_text_content(Some(&format!("{n}:{i}"))).unwrap();
                    root.append_child(&item).unwrap();
                    assert_eq!(item.id(), format!("item-{n}-{i}"));
                    assert!(root.contains(Some(&item)).unwrap());
                }
            })
        })
        .collect();
    for worker in workers {
        worker.join().unwrap();
    }
    assert_eq!(root.child_element_count(), 320, "every thread's children are there");
    for n in 0..8 {
        // One thread's own children keep the order it appended them in.
        let found = document.query_selector_all(&format!("[id^=item-{n}-]")).unwrap();
        let ids: Vec<String> = (0..found.length()).map(|i| Element::downcast(&found.item(i).unwrap().unwrap()).unwrap().id()).collect();
        let expected: Vec<String> = (0..40).map(|i| format!("item-{n}-{i}")).collect();
        assert_eq!(ids, expected);
    }
    assert_eq!(margen_abi::testing::wrong_thread_calls(), 0);
}

#[test]
fn a_window_made_on_one_thread_is_used_from_others_and_dropped_on_a_third() {
    let _turn = turn();
    let made = thread::spawn(|| window("<p>made elsewhere</p>")).join().unwrap();
    let text = thread::scope(|scope| {
        scope.spawn(|| made.document().query_selector("p").unwrap().unwrap().text_content()).join().unwrap()
    });
    assert_eq!(text.as_deref(), Some("made elsewhere"));
    let objects = margen_abi::testing::live_objects();
    assert!(objects > 0);
    thread::spawn(move || drop(made)).join().unwrap();
    assert_eq!(margen_abi::testing::live_objects(), 0, "dropping the window and its document on another thread releases them");
}

#[test]
fn a_listener_runs_on_the_thread_that_dispatched_the_event() {
    let _turn = turn();
    let window = window("<div id=a><span id=b></span></div>");
    let document = window.document();
    let target = document.query_selector("#b").unwrap().unwrap();
    let seen: Arc<Mutex<Vec<(ThreadId, String)>>> = Arc::default();
    let record = seen.clone();
    let listener = EventListener::new(move |event: &Event| {
        // A listener calls the engine, from whichever thread is running it.
        let current = event.current_target().map(|t| Element::downcast(&t).map(|e| e.id()).unwrap_or_default()).unwrap_or_default();
        record.lock().unwrap().push((thread::current().id(), format!("{}@{current}", event.type_())));
    });
    target.add_event_listener("ping", Some(&listener), None).unwrap();
    let ancestor = document.query_selector("#a").unwrap().unwrap();
    ancestor.add_event_listener("ping", Some(&listener), None).unwrap();

    let dispatch = |element: Element| {
        thread::spawn(move || {
            let event = Event::new("ping", Some(&margen::dom::EventInit { bubbles: true, ..Default::default() })).unwrap();
            element.dispatch_event(&event).unwrap();
            thread::current().id()
        })
        .join()
        .unwrap()
    };
    let first = dispatch(target.clone());
    let second = dispatch(target.clone());
    assert_ne!(first, second);
    let seen = seen.lock().unwrap().clone();
    assert_eq!(seen.len(), 4, "the target and its ancestor heard each of the two events");
    assert_eq!(seen.iter().filter(|(thread, _)| *thread == first).count(), 2);
    assert_eq!(seen.iter().filter(|(thread, _)| *thread == second).count(), 2);
    assert_eq!(seen[0].1, "ping@b");
    assert_eq!(seen[1].1, "ping@a");
}

#[test]
fn a_batch_runs_on_the_document_thread_with_its_listeners() {
    let _turn = turn();
    let window = window("<ul id=list></ul>");
    let document = window.document();
    let list = document.query_selector("#list").unwrap().unwrap();
    let listener_thread: Arc<Mutex<Vec<ThreadId>>> = Arc::default();
    let record = listener_thread.clone();
    let listener = EventListener::new(move |_| record.lock().unwrap().push(thread::current().id()));
    list.add_event_listener("ping", Some(&listener), None).unwrap();

    let handed_over = margen_abi::testing::handed_over_calls();
    let (batch_thread, count) = window
        .batch(|document| {
            let list = document.query_selector("#list").unwrap().unwrap();
            for i in 0..100 {
                let item = document.create_element("li", None).unwrap();
                item.set_text_content(Some(&i.to_string())).unwrap();
                list.append_child(&item).unwrap();
            }
            list.dispatch_event(&Event::new("ping", None).unwrap()).unwrap();
            (thread::current().id(), list.child_element_count())
        })
        .unwrap();
    assert_eq!(count, 100);
    assert_eq!(*listener_thread.lock().unwrap(), [batch_thread], "the listener of a batch runs on the document thread");
    assert!(margen_abi::testing::handed_over_calls() - handed_over < 10, "three hundred calls cost a handful of hand-overs, not three hundred");
    assert_ne!(batch_thread, thread::current().id());
}

#[test]
fn a_listener_that_fails_to_be_called_back_never_corrupts_the_document() {
    // Many threads dispatch at once; each listener call re-enters the engine and edits the document.
    let _turn = turn();
    let window = window("<div id=box></div>");
    let document = window.document();
    let target = document.query_selector("#box").unwrap().unwrap();
    let heard = Arc::new(AtomicUsize::new(0));
    let count = heard.clone();
    let listener = EventListener::new(move |event: &Event| {
        let target = Element::downcast(&event.current_target().unwrap()).unwrap();
        target.set_attribute("data-last", &count.fetch_add(1, Ordering::SeqCst).to_string()).unwrap();
        target.class_list().add(&["heard"]).unwrap();
    });
    target.add_event_listener("ping", Some(&listener), None).unwrap();
    let workers: Vec<_> = (0..8)
        .map(|_| {
            let target = target.clone();
            thread::spawn(move || {
                for _ in 0..25 {
                    target.dispatch_event(&Event::new("ping", None).unwrap()).unwrap();
                }
            })
        })
        .collect();
    for worker in workers {
        worker.join().unwrap();
    }
    assert_eq!(heard.load(Ordering::SeqCst), 200);
    assert_eq!(target.class_name(), "heard");
}

/// Prints what a call costs on and off the document thread (run with `--nocapture`; the numbers are recorded in
/// docs/BINDINGS.md). It fails only if a hand-over takes a millisecond.
#[test]
fn what_a_call_costs_on_and_off_the_document_thread() {
    let _turn = turn();
    let window = window("<p id=p class='x y'>text</p>");
    let element = window.document().query_selector("#p").unwrap().unwrap();
    const ROUNDS: u32 = 10_000;
    let measure = |body: &dyn Fn()| {
        (0..5)
            .map(|_| {
                let start = Instant::now();
                for _ in 0..ROUNDS {
                    body();
                }
                start.elapsed().as_nanos() as f64 / f64::from(ROUNDS)
            })
            .fold(f64::MAX, f64::min)
    };
    let read_id = || {
        std::hint::black_box(element.id());
    };
    let off_read = measure(&read_id);
    let on_read = window.batch(|_| measure(&read_id)).unwrap();
    let set = || {
        element.set_attribute("data-x", "1").unwrap();
    };
    let off_set = measure(&set);
    let on_set = window.batch(|_| measure(&set)).unwrap();
    println!("margen per call, on the document thread / from another thread:");
    println!("  element.id():                 {on_read:.0} ns / {off_read:.0} ns");
    println!("  element.setAttribute(a, b):   {on_set:.0} ns / {off_set:.0} ns");
    assert!(off_read < 1_000_000.0 && off_set < 1_000_000.0);
}

#[test]
fn a_panic_in_a_batch_reaches_the_caller_and_the_window_goes_on_working() {
    let _turn = turn();
    let window = window("<p>one</p>");
    let caught = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| window.batch(|_| panic!("from the batch"))));
    let payload = caught.err().expect("the panic is resumed on the caller");
    assert_eq!(payload.downcast_ref::<&str>(), Some(&"from the batch"));
    assert!(window.batch(|document| document.query_selector("p").unwrap().is_some()).unwrap());
}

/// A listener runs on the thread that dispatched, while the document thread waits for it. Everything must still work
/// there, what goes through the engine's own queue (a new window, `init`, another crate's API) included.
#[test]
fn a_listener_on_any_thread_can_make_windows_and_use_other_crates() {
    let _turn = turn();
    let (sender, receiver) = std::sync::mpsc::channel();
    // A thread of its own, so that a deadlock fails the test instead of hanging it.
    thread::spawn(move || {
        let window = window("<div id=a></div>");
        let target = window.document().query_selector("#a").unwrap().unwrap();
        let done = Arc::new(AtomicUsize::new(0));
        let count = done.clone();
        let listener = EventListener::new(move |_| {
            assert!(margen::init());
            let other = Window::new(WindowInit { html: Some("<p>inside</p>".into()), ..Default::default() }).unwrap();
            assert_eq!(other.document().query_selector("p").unwrap().unwrap().text_content().as_deref(), Some("inside"));
            markdom::XmlDocument::new("about:blank", false).parse("<a/>").unwrap();
            assert!(margen_wtf::engine::run(margen_wtf::engine::is_engine_thread));
            count.fetch_add(1, Ordering::SeqCst);
        });
        target.add_event_listener("ping", Some(&listener), None).unwrap();
        target.dispatch_event(&Event::new("ping", None).unwrap()).unwrap();
        sender.send(done.load(Ordering::SeqCst)).unwrap();
    });
    let heard = receiver.recv_timeout(std::time::Duration::from_secs(60)).expect("the listener returned: no deadlock");
    assert_eq!(heard, 1);
}
