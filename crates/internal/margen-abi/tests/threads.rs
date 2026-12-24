//! The document thread and the release queue.
mod common;
use common::*;
use std::sync::{Mutex, MutexGuard, PoisonError};

/// The release queue and the count of live objects belong to the process, and tests run at the same time: a test that
/// uses them holds this, or it would drain what another test has queued.
fn release_queue() -> MutexGuard<'static, ()> {
    static QUEUE: Mutex<()> = Mutex::new(());
    QUEUE.lock().unwrap_or_else(PoisonError::into_inner)
}

#[test]
fn only_the_first_thread_becomes_the_document_thread() {
    on_document_thread(|| {
        assert!(margen_abi::is_document_thread());
        assert!(margen_abi::init_document_thread(), "asking again from the document thread still says yes");
    });
    assert!(!margen_abi::is_document_thread());
    assert!(!margen_abi::init_document_thread(), "another thread cannot take over");
    assert!(!margen_abi::is_document_thread());
}

#[test]
fn releases_from_other_threads_wait_for_the_drain() {
    let _queue = release_queue();
    // Create objects on the document thread and hand their raw handles to other threads, as a garbage collector
    // that finalises on its own thread would.
    let (before, handles) = on_document_thread(|| {
        let before = live_objects();
        let handles: Vec<usize> = (0..8).map(|i| new_object(&format!("o{i}")).unwrap().into_raw() as usize).collect();
        (before, handles)
    });
    let workers: Vec<_> = handles
        .into_iter()
        .map(|handle| std::thread::spawn(move || unsafe { margen_test_object_release_later(handle as *mut margen_test_object) }))
        .collect();
    for worker in workers {
        worker.join().unwrap();
    }
    on_document_thread(move || {
        assert_eq!(live_objects(), before + 8, "queued releases do not run until the queue is drained");
        assert_eq!(margen_abi::drain_release_queue(), 8);
        assert_eq!(live_objects(), before);
        assert_eq!(margen_abi::drain_release_queue(), 0);
    });
}

#[test]
fn the_untyped_queue_takes_any_release_function() {
    let _queue = release_queue();
    unsafe extern "C" fn release_root(handle: *mut std::ffi::c_void) {
        margen_test_root_release(handle.cast());
    }
    on_document_thread(|| {
        let before = live_objects();
        let root = new_root().into_raw();
        unsafe { margen_abi::release_later(root.cast(), release_root) };
        unsafe { margen_test_object_release_later(std::ptr::null_mut()) }; // ignored
        assert_eq!(live_objects(), before + 1);
        assert_eq!(margen_abi::drain_release_queue(), 1);
        assert_eq!(live_objects(), before);
    });
}
