//! A thread of the program's own as the engine thread (`margen_wtf::engine::adopt`), the way the language bindings of
//! the C API use the engine. Its own test program, since the engine thread is chosen once per process.

use std::sync::atomic::{AtomicUsize, Ordering};
use std::thread;

use margen_wtf::engine::{self, AdoptError, Initializer};
use margen_wtf::sys::margen_wtf_is_main_thread;

static INITIALIZED_ON: AtomicUsize = AtomicUsize::new(0);

fn thread_number() -> usize {
    // A number for the calling thread, to compare where things ran.
    thread_local!(static NUMBER: usize = {
        static NEXT: AtomicUsize = AtomicUsize::new(1);
        NEXT.fetch_add(1, Ordering::Relaxed)
    });
    NUMBER.with(|n| *n)
}

static INIT: Initializer = Initializer::new("adopted test initializer", || INITIALIZED_ON.store(thread_number(), Ordering::Relaxed));

#[test]
fn the_adopting_thread_runs_every_job_and_no_other_thread_can() {
    assert!(!engine::is_engine_thread());
    engine::adopt().expect("nothing else has started the engine");
    engine::adopt().expect("adopting again on the same thread is allowed");
    assert!(engine::is_engine_thread());
    // SAFETY: a plain query.
    assert!(unsafe { margen_wtf_is_main_thread() }, "the adopting thread is WebKit's main thread");

    // Jobs and initializers run here, directly.
    let here = thread_number();
    assert_eq!(engine::run(thread_number), here);
    INIT.ensure();
    assert_eq!(INITIALIZED_ON.load(Ordering::Relaxed), here, "the initializer ran on the adopting thread");

    // Another thread can neither adopt the engine nor send it a job.
    let other = thread::spawn(|| {
        let adopted = engine::adopt();
        let job = std::panic::catch_unwind(|| engine::run(|| ()));
        (adopted, job.map_err(|payload| payload.downcast_ref::<String>().cloned().unwrap_or_default()))
    })
    .join()
    .unwrap();
    assert_eq!(other.0, Err(AdoptError::AdoptedElsewhere));
    let message = other.1.expect_err("a job from another thread fails");
    assert!(message.contains("adopted"), "the failure says why: {message}");
}
