//! WebCore's per-thread data (`platform/ThreadGlobalData.cpp`, `PAL/pal/ThreadGlobalData.cpp`).

extern crate margen_wtf;

use std::sync::{Arc, Barrier};
use std::thread;

// The crate's test-support functions, declared in margen/wtf.h.
use margen_wtf::sys::margen_wtf_thread_global_data;

/// This thread's ThreadGlobalData, as WebCore sees it and as PAL sees it, as addresses.
fn thread_global_data() -> (usize, usize) {
    let mut pal = 0;
    // SAFETY: plain call; the object lives as long as the thread.
    let webcore = unsafe { margen_wtf_thread_global_data(&mut pal) };
    assert!(webcore != 0 && pal != 0);
    (webcore, pal)
}

#[test]
fn thread_global_one_per_thread() {
    let here = thread_global_data();
    assert_eq!(here, thread_global_data(), "a thread gets the same instance every time");
    assert_eq!(here.0, here.1, "WebCore and PAL share one instance per thread");

    // Every thread waits until all of them have their instance, so all are alive at once and none can reuse
    // another's freed memory.
    const THREADS: usize = 4;
    let barrier = Arc::new(Barrier::new(THREADS));
    let others: Vec<(usize, usize)> = (0..THREADS)
        .map(|_| {
            let barrier = Arc::clone(&barrier);
            thread::spawn(move || {
                let first = thread_global_data();
                assert_eq!(first, thread_global_data(), "a thread gets the same instance every time");
                barrier.wait();
                first
            })
        })
        .collect::<Vec<_>>()
        .into_iter()
        .map(|handle| handle.join().unwrap())
        .collect();
    for (index, other) in others.iter().enumerate() {
        assert_eq!(other.0, other.1, "thread {index}: WebCore and PAL share one instance");
        assert_ne!(other.0, here.0, "thread {index} has its own instance");
        for (later, again) in others.iter().enumerate().skip(index + 1) {
            assert_ne!(other.0, again.0, "threads {index} and {later} have their own instances");
        }
    }
}
