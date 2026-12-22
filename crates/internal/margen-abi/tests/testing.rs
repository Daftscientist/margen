//! The test counters that language bindings' tests read (margen_testing_* in margen/abi.h). This file is its own test
//! program with one test, because the counters are per process: it turns them on before anything else runs.
mod common;
use common::*;
use margen_abi::testing;

#[test]
fn the_counters_follow_strings_releases_and_calls_from_other_threads() {
    on_document_thread(testing::enable);

    // Strings: each one handed out is counted until it is freed, including the last error's.
    let raw = on_document_thread(|| {
        assert_eq!(testing::live_strings(), 0);
        let object = new_object("counted").unwrap();
        assert_eq!(name(&object), "counted");
        assert_eq!(testing::live_strings(), 0, "a string read and freed is not counted");
        let kept = unsafe { margen_test_object_name(object.as_ptr()) };
        assert_eq!(testing::live_strings(), 1, "a string not freed yet is counted");
        drop(kept);
        assert!(set_name(&object, "").is_err(), "an empty name is refused");
        assert_eq!(testing::live_strings(), 0, "the error's name and message were freed with it");
        assert_eq!(name_parts(&new_object("a-b-c").unwrap()).unwrap(), ["a", "b", "c"]);
        assert_eq!(testing::live_strings(), 0, "a freed array frees its strings");
        object.into_raw() as usize
    });

    // A release queued from another thread is pending until the document thread drains the queue.
    std::thread::spawn(move || unsafe { margen_test_object_release_later(raw as *mut margen_test_object) }).join().unwrap();
    on_document_thread(|| {
        assert_eq!(testing::pending_releases(), 1);
        assert_eq!(margen_abi::drain_release_queue(), 1);
        assert_eq!(testing::pending_releases(), 0);
        assert_eq!(testing::wrong_thread_calls(), 0, "queueing a release is allowed from any thread");
    });

    // A call from another thread is counted. Debug builds stop at the assertion instead, which is the check there; the
    // thread is joined before the document thread runs again, so the two never touch the object at once.
    if !cfg!(debug_assertions) {
        let raw = on_document_thread(|| new_object("elsewhere").unwrap().into_raw() as usize);
        std::thread::spawn(move || unsafe {
            let object = raw as *mut margen_test_object;
            margen_test_object_release(margen_test_object_retain(object));
        })
        .join()
        .unwrap();
        assert_eq!(testing::wrong_thread_calls(), 2, "the retain and the release");
        on_document_thread(|| unsafe { margen_test_object_release(raw as *mut margen_test_object) });
    }
}
