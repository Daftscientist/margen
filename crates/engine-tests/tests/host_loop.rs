//! The host-driven run loop on the engine thread, with the crates' work in it: functions dispatched to WebKit's main
//! thread run only when the host calls `run_pending`, on the engine thread, and can use any crate's Rust API there.

use std::sync::mpsc;
use std::sync::{Arc, Mutex};
use std::thread;
use std::time::{Duration, Instant};

use margen_wtf::{engine, HostLoop};

#[test]
fn dispatched_work_uses_the_crates_when_the_host_runs_it() {
    let (wake, woken) = mpsc::channel::<()>();
    let dispatcher = engine::run(|| {
        let host = HostLoop::attach().expect("the engine thread is WebKit's main thread");
        host.set_waker(move || {
            let _ = wake.send(());
        });
        host.dispatcher()
    });

    // Another thread queues work for the main thread: build a document from markup and read it back.
    let result = Arc::new(Mutex::new(None));
    thread::spawn({
        let result = result.clone();
        move || {
            dispatcher.dispatch(move || {
                assert!(engine::is_engine_thread());
                let document = domtree::Document::new("https://example.test/");
                markdom::parse_html_document(&document, "<p>queued</p>").unwrap();
                let color = cssparse::parse_value("color", "ReD").unwrap();
                *result.lock().unwrap() = Some((document.node().query_selector("p").unwrap().unwrap().text_content(), color));
            })
        }
    })
    .join()
    .unwrap();

    woken.recv_timeout(Duration::from_secs(10)).expect("the host is woken for the dispatched work");
    assert_eq!(*result.lock().unwrap(), None, "nothing runs until the host runs the loop");
    // The crates' own calls go through the engine thread too, without running the queued work.
    assert_eq!(cssparse::parse_value("color", "BLUE").as_deref(), Some("blue"));
    assert_eq!(*result.lock().unwrap(), None);

    // One pass runs everything queued before it. (What it returns depends on the timers the DOM started.)
    engine::run_pending(Instant::now());
    assert_eq!(*result.lock().unwrap(), Some(("queued".to_string(), "red".to_string())));
    engine::run(|| HostLoop::attach().unwrap().clear_waker());
}
