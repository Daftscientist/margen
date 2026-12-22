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

    // A call from another thread is handed to the document thread, so it is counted as that and not as a call on the
    // wrong thread. (Debug builds used to stop at an assertion here.)
    let raw = on_document_thread(|| new_object("elsewhere").unwrap().into_raw() as usize);
    let handed_over = testing::handed_over_calls();
    std::thread::spawn(move || unsafe {
        let object = raw as *mut margen_test_object;
        margen_test_object_release(margen_test_object_retain(object));
    })
    .join()
    .unwrap();
    assert_eq!(testing::handed_over_calls(), handed_over + 2, "the retain and the release");
    assert_eq!(testing::wrong_thread_calls(), 0, "and neither reached the engine on the wrong thread");
    on_document_thread(|| unsafe { margen_test_object_release(raw as *mut margen_test_object) });
}
