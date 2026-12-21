//! Observers of the host loop (the hook `WebCore::RunLoopObserver` is built on) are called when the host
//! drives the loop: before the pass's work (`Entry`, `AfterWaiting`) and after it (`BeforeWaiting`, `Exit`),
//! once per pass, in `order`, and never while the host does not call `run_pending`.
//!
//! WebKit has one main thread per process, so every check runs in this one test, on the thread that
//! attaches the loop.

use std::cell::Cell;
use std::rc::Rc;
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};

use margen_wtf::{Activity, HostLoop, Observer, Timer};

#[test]
fn observers_are_called_around_each_pass_the_host_runs() {
    let host = HostLoop::attach().expect("this test's thread is WebKit's main thread");
    let wakes = Arc::new(AtomicUsize::new(0));
    host.set_waker({
        let wakes = wakes.clone();
        move || {
            wakes.fetch_add(1, Ordering::SeqCst);
        }
    });
    assert_eq!(host.run_pending(Instant::now()), None);

    let log: Arc<Mutex<Vec<&'static str>>> = Arc::default();
    let note = |what: &'static str| {
        let log = log.clone();
        move || log.lock().unwrap().push(what)
    };

    // An observer on an idle loop wakes the host, so it is called without other work having to arrive.
    // It is called once per pass at the end, though it watches both BeforeWaiting and Exit.
    let wakes_before = wakes.load(Ordering::SeqCst);
    let end_of_pass = Observer::new(&host, &[Activity::BeforeWaiting, Activity::Exit], 1, true, note("end"));
    assert!(wakes.load(Ordering::SeqCst) > wakes_before, "registering an observer must wake the host");
    // An observer registered earlier in `order` is called first, even if it was registered later.
    let first_at_end = Observer::new(&host, &[Activity::BeforeWaiting], 0, true, note("end, first"));
    let start_of_pass = Observer::new(&host, &[Activity::Entry, Activity::AfterWaiting], 0, true, note("start"));
    assert!(log.lock().unwrap().is_empty(), "nothing is called before the host runs a pass");

    host.run_pending(Instant::now());
    assert_eq!(*log.lock().unwrap(), ["start", "end, first", "end"]);

    // The pass's own work runs between the two groups.
    log.lock().unwrap().clear();
    let timer = Timer::new(&host, note("timer"));
    timer.start_one_shot(Duration::ZERO);
    host.dispatcher().dispatch(note("function"));
    host.run_pending(Instant::now());
    assert_eq!(*log.lock().unwrap(), ["start", "timer", "function", "end, first", "end"]);

    // A one-shot observer is called in the next pass only, and not again.
    log.lock().unwrap().clear();
    let once = Rc::new(Cell::new(0));
    let one_shot = Observer::new(&host, &[Activity::BeforeWaiting], 2, false, {
        let once = once.clone();
        move || once.set(once.get() + 1)
    });
    host.run_pending(Instant::now());
    host.run_pending(Instant::now());
    assert_eq!(once.get(), 1);
    assert_eq!(log.lock().unwrap().iter().filter(|what| **what == "end").count(), 2, "repeating observers run in every pass");

    // A dropped observer is not called again.
    log.lock().unwrap().clear();
    drop(one_shot);
    drop(end_of_pass);
    drop(first_at_end);
    host.run_pending(Instant::now());
    assert_eq!(*log.lock().unwrap(), ["start"]);
    drop(start_of_pass);
    log.lock().unwrap().clear();
    host.run_pending(Instant::now());
    assert!(log.lock().unwrap().is_empty());

    // Nothing is called while the host does not run the loop.
    let idle_calls = Rc::new(Cell::new(0));
    let _idle = Observer::new(&host, &[Activity::BeforeWaiting], 0, true, {
        let idle_calls = idle_calls.clone();
        move || idle_calls.set(idle_calls.get() + 1)
    });
    std::thread::sleep(Duration::from_millis(20));
    assert_eq!(idle_calls.get(), 0);
    host.run_pending(Instant::now());
    assert_eq!(idle_calls.get(), 1);
}
