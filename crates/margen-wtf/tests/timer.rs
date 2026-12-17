//! WebCore timers (`platform/Timer.cpp`, `ThreadTimers.cpp`, `MainThreadSharedTimer.cpp`) on WTF's main run loop, driven the way a host
//! drives it (RunLoop::runPendingWork(), see src/host_loop.rs).
//!
//! WebCore's shared timer runs only on the thread that called `WTF::initializeMainThread()`, and fires from that
//! thread's run loop. The test harness runs tests in parallel on worker threads, so this binary starts one dedicated
//! main thread and every test sends its timer work there: whatever order or parallelism the tests run with, all
//! timer code runs on that one thread, one case at a time.

extern crate margen_wtf;

use std::cell::Cell;
use std::ffi::c_void;
use std::sync::mpsc;
use std::sync::{Mutex, OnceLock};
use std::thread;
use std::time::{Duration, Instant};

#[repr(C)]
struct Timer {
    _private: [u8; 0],
}

extern "C" {
    fn margen_wtf_initialize_main_thread();
    fn margen_wtf_is_main_thread() -> bool;
    fn margen_wtf_run_pending_work();
    fn margen_wtf_timer_create(fired: extern "C" fn(*mut c_void), context: *mut c_void) -> *mut Timer;
    fn margen_wtf_timer_start_one_shot(timer: *mut Timer, seconds: f64);
    fn margen_wtf_timer_stop(timer: *mut Timer);
    fn margen_wtf_timer_is_active(timer: *const Timer) -> bool;
    fn margen_wtf_timer_destroy(timer: *mut Timer);
}

type Job = Box<dyn FnOnce() + Send>;

/// Run `job` on the dedicated main thread and wait for it. A panic in the job fails the calling test.
fn on_main_thread<R: Send + 'static>(job: impl FnOnce() -> R + Send + 'static) -> R {
    static MAIN: OnceLock<Mutex<mpsc::Sender<Job>>> = OnceLock::new();
    let sender = MAIN.get_or_init(|| {
        let (sender, receiver) = mpsc::channel::<Job>();
        thread::Builder::new()
            .name("wtf-main".into())
            .spawn(move || {
                // SAFETY: first WTF call of the process, on the thread that keeps the main run loop.
                unsafe { margen_wtf_initialize_main_thread() };
                for job in receiver {
                    job();
                }
            })
            .expect("spawn the WTF main thread");
        Mutex::new(sender)
    });
    let (result_sender, result) = mpsc::channel();
    let job: Job = Box::new(move || {
        let outcome = std::panic::catch_unwind(std::panic::AssertUnwindSafe(job));
        let _ = result_sender.send(outcome);
    });
    sender.lock().unwrap().send(job).expect("the WTF main thread is gone");
    match result.recv().expect("the WTF main thread is gone") {
        Ok(value) => value,
        Err(panic) => std::panic::resume_unwind(panic),
    }
}

/// Counts how often a timer fired. The counter lives on the main thread for the whole case.
extern "C" fn count_fired(context: *mut c_void) {
    // SAFETY: context is the &Cell<u32> the case passed to margen_wtf_timer_create, alive until the timer is destroyed.
    let count = unsafe { &*(context as *const Cell<u32>) };
    count.set(count.get() + 1);
}

/// Run the main run loop's pending work, as a host would, until `done` returns true or `limit` passes.
fn cycle_until(limit: Duration, mut done: impl FnMut() -> bool) {
    let start = Instant::now();
    while !done() && start.elapsed() < limit {
        // SAFETY: called on the main thread.
        unsafe { margen_wtf_run_pending_work() };
        thread::sleep(Duration::from_millis(1));
    }
}

#[test]
fn timer_fires_once() {
    let fired = on_main_thread(|| unsafe {
        assert!(margen_wtf_is_main_thread());
        let count = Cell::new(0u32);
        let timer = margen_wtf_timer_create(count_fired, &count as *const Cell<u32> as *mut c_void);
        margen_wtf_timer_start_one_shot(timer, 0.01);
        assert!(margen_wtf_timer_is_active(timer));
        cycle_until(Duration::from_secs(5), || count.get() > 0);
        // Keep cycling well past the delay: a one-shot timer must not fire again.
        cycle_until(Duration::from_millis(100), || false);
        let active = margen_wtf_timer_is_active(timer);
        margen_wtf_timer_destroy(timer);
        assert!(!active, "a one-shot timer is inactive after it fired");
        count.get()
    });
    assert_eq!(fired, 1, "the one-shot timer fired {fired} times");
}

#[test]
fn timer_stop_cancels() {
    let fired = on_main_thread(|| unsafe {
        let count = Cell::new(0u32);
        let timer = margen_wtf_timer_create(count_fired, &count as *const Cell<u32> as *mut c_void);
        margen_wtf_timer_start_one_shot(timer, 0.01);
        margen_wtf_timer_stop(timer);
        assert!(!margen_wtf_timer_is_active(timer));
        // Cycle well past the delay: the stopped timer must stay silent.
        cycle_until(Duration::from_millis(200), || false);
        margen_wtf_timer_destroy(timer);
        count.get()
    });
    assert_eq!(fired, 0, "a stopped timer fired {fired} times");
}
