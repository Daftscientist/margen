//! Nothing scheduled on the host loop runs unless the host calls `run_pending`: not timers that are long
//! overdue, not work dispatched from the loop's own thread or from others.
//!
//! WebKit has one main thread per process, so every check runs in this one test, on the thread that
//! attaches the loop.

use std::cell::Cell;
use std::rc::Rc;
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::Arc;
use std::thread;
use std::time::{Duration, Instant};

use margen_wtf::{AttachError, HostLoop, Timer};

#[test]
fn nothing_runs_until_the_host_calls_run_pending() {
    let host = HostLoop::attach().expect("this test's thread is WebKit's main thread");
    // The loop belongs to this thread now: no other thread can attach it.
    assert_eq!(thread::spawn(|| HostLoop::attach().map(drop)).join().unwrap(), Err(AttachError::NotMainThread));
    // Attaching again on this thread gives another handle to the same loop.
    let same = HostLoop::attach().expect("attaching again on the main thread");

    let one_shot_fired = Rc::new(Cell::new(0));
    let one_shot = Timer::new(&host, {
        let fired = one_shot_fired.clone();
        move || fired.set(fired.get() + 1)
    });
    let repeating_fired = Rc::new(Cell::new(0));
    let repeating = Timer::new(&same, {
        let fired = repeating_fired.clone();
        move || fired.set(fired.get() + 1)
    });
    let dispatched = Arc::new(AtomicUsize::new(0));

    one_shot.start_one_shot(Duration::ZERO);
    repeating.start_repeating(Duration::from_millis(1));
    let local = dispatched.clone();
    host.dispatcher().dispatch(move || {
        local.fetch_add(1, Ordering::SeqCst);
    });
    let dispatcher = host.dispatcher();
    let remote = dispatched.clone();
    thread::spawn(move || {
        dispatcher.dispatch(move || {
            remote.fetch_add(1, Ordering::SeqCst);
        })
    })
    .join()
    .unwrap();

    // Real time passes well beyond every deadline; nothing runs by itself.
    thread::sleep(Duration::from_millis(50));
    assert_eq!(one_shot_fired.get(), 0);
    assert_eq!(repeating_fired.get(), 0);
    assert_eq!(dispatched.load(Ordering::SeqCst), 0);
    assert!(one_shot.is_active() && repeating.is_active());

    // One call runs everything due, once.
    let next = host.run_pending(Instant::now()).expect("the repeating timer is still scheduled");
    assert_eq!(one_shot_fired.get(), 1);
    assert_eq!(repeating_fired.get(), 1);
    assert_eq!(dispatched.load(Ordering::SeqCst), 2);
    assert!(!one_shot.is_active());
    assert!(repeating.is_active());

    // The repeating timer is overdue again, yet waits for the next call.
    thread::sleep(Duration::from_millis(20));
    assert!(Instant::now() > next);
    assert_eq!(repeating_fired.get(), 1);
    host.run_pending(Instant::now());
    assert_eq!(repeating_fired.get(), 2);

    // A time before a deadline runs nothing.
    repeating.stop();
    one_shot.start_one_shot(Duration::from_secs(60));
    let now = Instant::now();
    let deadline = host.run_pending(now).expect("the one-shot timer is scheduled");
    assert!(deadline > now + Duration::from_secs(59));
    assert_eq!(one_shot_fired.get(), 1);
    one_shot.stop();
    assert_eq!(host.run_pending(Instant::now()), None);
}
