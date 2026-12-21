//! The engine thread (`margen_wtf::engine`): one thread, WebKit's main thread, that every crate's native calls run
//! on, the initializers crates register on it, and the host-driven run loop driven on it.
//!
//! Tests run on threads of their own, as a program's threads would; they all share the one engine thread.

use std::ffi::CString;
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::mpsc;
use std::sync::{Arc, Barrier, Mutex};
use std::thread;
use std::time::{Duration, Instant};

use margen_wtf::engine::{self, Initializer, NativePtr};
use margen_wtf::{HostLoop, Timer};

#[repr(C)]
struct Bytes {
    data: *mut u8,
    length: usize,
}

extern "C" {
    fn margen_wtf_is_main_thread() -> bool;
    fn margen_wtf_common_atom(name: *const std::os::raw::c_char, is_table_atom: *mut bool) -> Bytes;
    fn margen_wtf_bytes_free(bytes: Bytes);
}

const WAIT: Duration = Duration::from_secs(10);

fn is_main_thread() -> bool {
    // SAFETY: a plain query, from any thread.
    unsafe { margen_wtf_is_main_thread() }
}

/// Whether the common atom named `name` is the atom the calling thread's atom table holds for its text.
fn common_atom_is_in_this_threads_table(name: &str) -> bool {
    let name = CString::new(name).unwrap();
    let mut is_table_atom = false;
    // SAFETY: `name` is NUL-terminated; the returned buffer is freed once.
    unsafe { margen_wtf_bytes_free(margen_wtf_common_atom(name.as_ptr(), &mut is_table_atom)) };
    is_table_atom
}

#[test]
fn the_engine_thread_is_webkits_main_thread() {
    assert!(!engine::is_engine_thread());
    let (engine_thread, main, atoms) =
        engine::run(|| (thread::current().id(), is_main_thread(), common_atom_is_in_this_threads_table("textHTMLContentType")));
    assert_ne!(engine_thread, thread::current().id(), "jobs run on the engine thread, not the caller's");
    assert!(main, "the engine thread is WebKit's main thread");
    assert!(atoms, "the common atom strings are built in the engine thread's atom table");
    assert!(!is_main_thread(), "the calling thread is not");
    assert!(engine::run(engine::is_engine_thread));
}

#[test]
fn every_thread_reaches_the_same_engine_thread() {
    let barrier = Arc::new(Barrier::new(8));
    let threads: Vec<_> = (0..8)
        .map(|_| {
            let barrier = barrier.clone();
            thread::spawn(move || {
                barrier.wait();
                (0..50).map(|_| engine::run(|| thread::current().id())).collect::<Vec<_>>()
            })
        })
        .collect();
    let mut seen: Vec<_> = threads.into_iter().flat_map(|t| t.join().unwrap()).collect();
    seen.dedup();
    assert_eq!(seen.len(), 1, "one engine thread for the whole process");
    assert_eq!(seen[0], engine::run(|| thread::current().id()));
}

#[test]
fn jobs_may_borrow_from_the_caller_and_nest() {
    let words = vec!["engine".to_string(), "thread".to_string()];
    let joined = engine::run(|| words.join(" "));
    assert_eq!(joined, "engine thread");
    // A job that calls back into `run` (as native callbacks into a crate's Rust API do) runs the inner job in place.
    let depth = engine::run(|| engine::run(|| engine::run(|| 3)));
    assert_eq!(depth, 3);
}

#[test]
fn a_panicking_job_fails_its_caller_and_the_engine_thread_keeps_running() {
    let caught = thread::spawn(|| engine::run(|| panic!("job failed on purpose"))).join();
    let message = *caught.expect_err("the panic reaches the caller").downcast::<&str>().unwrap();
    assert_eq!(message, "job failed on purpose");
    assert_eq!(engine::run(|| 1 + 1), 2);
}

static RUNS: AtomicUsize = AtomicUsize::new(0);
static RAN_ON_MAIN_THREAD: AtomicUsize = AtomicUsize::new(0);

fn count_run() {
    RUNS.fetch_add(1, Ordering::SeqCst);
    if is_main_thread() {
        RAN_ON_MAIN_THREAD.fetch_add(1, Ordering::SeqCst);
    }
}

static COUNTED: Initializer = Initializer::new("counted", count_run);

#[test]
fn an_initializer_runs_once_on_the_engine_thread_before_its_jobs() {
    let barrier = Arc::new(Barrier::new(6));
    let threads: Vec<_> = (0..6)
        .map(|_| {
            let barrier = barrier.clone();
            thread::spawn(move || {
                barrier.wait();
                COUNTED.run(|| RUNS.load(Ordering::SeqCst))
            })
        })
        .collect();
    for thread in threads {
        assert_eq!(thread.join().unwrap(), 1, "every job sees the initializer done, exactly once");
    }
    COUNTED.ensure();
    assert!(COUNTED.is_done());
    assert_eq!(RUNS.load(Ordering::SeqCst), 1);
    assert_eq!(RAN_ON_MAIN_THREAD.load(Ordering::SeqCst), 1, "it ran on the engine thread");
    assert_eq!(COUNTED.name(), "counted");
}

static ORDER: Mutex<Vec<&str>> = Mutex::new(Vec::new());

fn tables() {
    ORDER.lock().unwrap().push("tables");
}

fn layer() {
    // An initializer that builds on another one asks for it first.
    TABLES.ensure();
    ORDER.lock().unwrap().push("layer");
}

static TABLES: Initializer = Initializer::new("tables", tables);
static LAYER: Initializer = Initializer::new("layer", layer);

#[test]
fn initializers_build_on_each_other() {
    LAYER.run(|| ());
    TABLES.run(|| ());
    LAYER.ensure();
    assert_eq!(*ORDER.lock().unwrap(), ["tables", "layer"]);
}

#[test]
fn native_pointers_cross_into_jobs() {
    let value = Box::into_raw(Box::new(41u32));
    let pointer = NativePtr::new(value);
    assert!(!pointer.is_null());
    let read = engine::run(move || {
        // SAFETY: `value` is a live Box, used by one thread at a time.
        unsafe { *pointer.get::<u32>() += 1 };
        unsafe { *pointer.get::<u32>() }
    });
    assert_eq!(read, 42);
    // SAFETY: made by Box::into_raw above, freed once.
    drop(unsafe { Box::from_raw(value) });
}

#[test]
fn the_host_drives_the_run_loop_on_the_engine_thread() {
    // Attaching the loop on a thread of the program's own fails: WebKit's main thread is the engine thread.
    engine::start();
    assert!(HostLoop::attach().is_err());

    let (wake, woken) = mpsc::channel::<()>();
    let fired = Arc::new(AtomicUsize::new(0));
    let fired_on = Arc::new(Mutex::new(Vec::new()));

    // Timers, the waker and the clock are set up inside a job, on the loop's thread.
    engine::run(|| {
        let host = HostLoop::attach().expect("the engine thread is WebKit's main thread");
        host.set_waker(move || {
            let _ = wake.send(());
        });
        let fired = fired.clone();
        let fired_on = fired_on.clone();
        // The timer stays on the engine thread for the rest of the process.
        let timer = Box::leak(Box::new(Timer::new(&host, move || {
            fired.fetch_add(1, Ordering::SeqCst);
            fired_on.lock().unwrap().push(thread::current().id());
        })));
        timer.start_one_shot(Duration::from_millis(1));
    });

    // Nothing runs on its own: the timer waits for the host's pass even after its deadline.
    thread::sleep(Duration::from_millis(20));
    assert_eq!(fired.load(Ordering::SeqCst), 0, "the engine thread runs no timers by itself");
    assert_eq!(engine::run_pending(Instant::now()), None, "the pass fired the only timer");
    assert_eq!(fired.load(Ordering::SeqCst), 1);
    assert_eq!(*fired_on.lock().unwrap(), [engine::run(|| thread::current().id())]);

    // Work dispatched from another thread wakes the host and runs in its next pass, on the engine thread.
    while woken.try_recv().is_ok() {}
    let dispatcher = engine::run(|| HostLoop::attach().unwrap().dispatcher());
    let ran_on = Arc::new(Mutex::new(None));
    thread::spawn({
        let ran_on = ran_on.clone();
        move || dispatcher.dispatch(move || *ran_on.lock().unwrap() = Some((thread::current().id(), engine::is_engine_thread())))
    })
    .join()
    .unwrap();
    woken.recv_timeout(WAIT).expect("the waker is called for dispatched work");
    assert_eq!(*ran_on.lock().unwrap(), None, "dispatched work waits for the host");
    engine::run_pending(Instant::now());
    let (thread, on_engine) = ran_on.lock().unwrap().expect("the pass ran the dispatched function");
    assert!(on_engine);
    assert_eq!(thread, engine::run(|| thread::current().id()));

    engine::run(|| HostLoop::attach().unwrap().clear_waker());
}
