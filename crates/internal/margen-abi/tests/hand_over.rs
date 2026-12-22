//! Calls from any thread: handed to the document thread, with the result and the last error brought back; callbacks on
//! the thread of the call that caused them. The rules are "Threads" in `margen/abi.h`.
mod common;
use common::*;
use margen_abi::testing;
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::{Arc, Mutex, Once};
use std::thread::{self, ThreadId};
use std::time::Instant;

/// The counters are per process and the tests share the engine, so the tests that read them take turns.
static TURN: Mutex<()> = Mutex::new(());
static COUNTING: Once = Once::new();

fn turn() -> std::sync::MutexGuard<'static, ()> {
    COUNTING.call_once(|| on_document_thread(testing::enable));
    TURN.lock().unwrap_or_else(|poisoned| poisoned.into_inner())
}

#[test]
fn a_call_on_the_document_thread_runs_directly_and_one_elsewhere_is_handed_over() {
    let _turn = turn();
    let object = new_object("direct").unwrap();

    let before = testing::handed_over_calls();
    on_document_thread(|| assert_eq!(name(&object), "direct"));
    assert_eq!(testing::handed_over_calls(), before, "a call on the document thread is not handed over");

    let before = testing::handed_over_calls();
    assert_eq!(name(&object), "direct", "this test thread is not the document thread");
    assert_eq!(testing::handed_over_calls(), before + 1, "one call, one hand-over");
    assert_eq!(testing::wrong_thread_calls(), 0, "nothing reached the engine on the wrong thread");
}

#[test]
fn many_threads_share_one_set_of_objects() {
    let _turn = turn();
    let shared = new_object("shared").unwrap();
    let before = on_document_thread(live_objects);
    let workers: Vec<_> = (0..16)
        .map(|n| {
            let shared = shared.clone();
            thread::spawn(move || {
                for i in 0..50 {
                    let own = new_object(&format!("t{n}-{i}")).unwrap();
                    assert_eq!(name(&own), format!("t{n}-{i}"));
                    assert_eq!(name_parts(&own).unwrap(), [format!("t{n}"), i.to_string()]);
                    set_name(&shared, &format!("by{n}")).unwrap();
                    assert!(name(&shared).starts_with("by"), "a whole name, never half of two");
                }
            })
        })
        .collect();
    for worker in workers {
        worker.join().unwrap();
    }
    assert_eq!(on_document_thread(live_objects), before, "every object a thread made was released by it");
    assert_eq!(testing::wrong_thread_calls(), 0);
}

#[test]
fn an_error_comes_back_to_the_thread_that_made_the_call() {
    let _turn = turn();
    let workers: Vec<_> = (0..4)
        .map(|n| {
            thread::spawn(move || {
                for _ in 0..25 {
                    let empty = new_object("").unwrap_err();
                    assert_eq!(empty.name, "SyntaxError");
                    assert_eq!(empty.message, "The name is empty.");
                    let spaced = new_object(&format!("a b{n}")).unwrap_err();
                    assert_eq!(spaced.name, "InvalidCharacterError");
                    assert_eq!(spaced.code, margen_abi::ErrorCode::InvalidCharacter);
                }
            })
        })
        .collect();
    for worker in workers {
        worker.join().unwrap();
    }
    // This thread made no failing call: nothing from the other threads is its last error.
    assert_eq!(unsafe { margen_abi::sys::margen_last_error_code() }, 0);
    assert_eq!(testing::live_strings(), 0, "the error strings were freed");
}

#[test]
fn a_callback_runs_on_the_thread_that_made_the_call() {
    let _turn = turn();
    let object = new_object("listener").unwrap();
    let seen: Arc<Mutex<Vec<(ThreadId, String)>>> = Arc::default();
    let record = seen.clone();
    // Registered on this thread; the closure may run on any thread that fires the object.
    set_callback(&object, move |target, value| {
        // A callback may call the engine: it is a nested call, made from the thread that is running the callback.
        record.lock().unwrap().push((thread::current().id(), format!("{}:{value}", name(target))));
    });

    let before = testing::callbacks_on_caller();
    let own = thread::current().id();
    fire(&object, 1).unwrap();
    let other = {
        let object = object.clone();
        thread::spawn(move || {
            fire(&object, 2).unwrap();
            thread::current().id()
        })
        .join()
        .unwrap()
    };
    on_document_thread(|| fire(&object, 3).unwrap());
    let document = on_document_thread(|| thread::current().id());

    let seen = seen.lock().unwrap().clone();
    assert_eq!(
        seen,
        [(own, "listener:1".into()), (other, "listener:2".into()), (document, "listener:3".into())],
        "each callback ran on the thread whose call fired it, the one from the document thread on the document thread"
    );
    assert_eq!(testing::callbacks_on_caller(), before + 2, "the two foreign calls delivered callbacks to their callers");
    clear_callback(&object);
}

#[test]
fn a_callback_can_fire_again_and_release_what_it_was_given() {
    let _turn = turn();
    let object = new_object("again").unwrap();
    let depth = Arc::new(AtomicUsize::new(0));
    let counter = depth.clone();
    let seen = Arc::new(Mutex::new(Vec::new()));
    let log = seen.clone();
    set_callback(&object, move |target, value| {
        log.lock().unwrap().push(value);
        counter.fetch_add(1, Ordering::SeqCst);
        if value > 0 {
            fire(target, value - 1).unwrap(); // re-entrant: the callback fires the object that is firing
        }
        let kept = same_object(target); // and takes and drops references of its own
        drop(kept);
    });
    let workers: Vec<_> = (0..4)
        .map(|_| {
            let object = object.clone();
            thread::spawn(move || fire(&object, 3).unwrap())
        })
        .collect();
    for worker in workers {
        worker.join().unwrap();
    }
    assert_eq!(depth.load(Ordering::SeqCst), 16, "four threads, each four deep");
    assert_eq!(seen.lock().unwrap().len(), 16);
    clear_callback(&object);
}

#[test]
fn user_data_is_freed_on_the_thread_that_replaced_the_callback() {
    let _turn = turn();
    struct Reports(Arc<Mutex<Option<ThreadId>>>);
    impl Drop for Reports {
        fn drop(&mut self) {
            *self.0.lock().unwrap() = Some(thread::current().id());
        }
    }
    let object = new_object("freed").unwrap();
    let freed_on = Arc::new(Mutex::new(None));
    let reports = Reports(freed_on.clone());
    set_callback(&object, move |_, _| {
        let _ = &reports;
    });
    let replacer = {
        let object = object.clone();
        thread::spawn(move || {
            clear_callback(&object);
            thread::current().id()
        })
        .join()
        .unwrap()
    };
    assert_eq!(*freed_on.lock().unwrap(), Some(replacer), "the closure was dropped by the thread whose call freed it");
}

#[test]
fn a_job_runs_on_the_document_thread_with_direct_calls_and_direct_callbacks() {
    let _turn = turn();
    let object = new_object("job").unwrap();
    let ran_on = Arc::new(Mutex::new(Vec::new()));
    let record = ran_on.clone();
    set_callback(&object, move |_, _| record.lock().unwrap().push(thread::current().id()));

    let before = testing::handed_over_calls();
    let (job_thread, names) = margen_abi::run_on_document_thread(|| {
        assert!(margen_abi::is_document_thread());
        fire(&object, 7).unwrap();
        // Ten calls inside the job are ten direct calls.
        let names: Vec<String> = (0..10).map(|_| name(&object)).collect();
        (thread::current().id(), names)
    })
    .expect("the document thread runs the job");
    assert_eq!(testing::handed_over_calls(), before + 1, "ten calls and a callback cost one hand-over");
    assert_eq!(names, ["job"; 10]);
    assert_eq!(*ran_on.lock().unwrap(), [job_thread], "the callback of a job runs on the document thread too");
    clear_callback(&object);

    // A posted job returns at once and runs later, on the document thread.
    let (sender, receiver) = std::sync::mpsc::channel();
    assert!(margen_abi::post_to_document_thread(move || sender.send((margen_abi::is_document_thread(), thread::current().id())).unwrap()));
    assert_eq!(receiver.recv().unwrap(), (true, job_thread));
}

#[test]
fn references_released_from_finaliser_threads_wait_for_a_drain_from_any_thread() {
    let _turn = turn();
    let before = on_document_thread(live_objects);
    let raws: Vec<usize> = (0..8).map(|i| new_object(&format!("g{i}")).unwrap().into_raw() as usize).collect();
    assert_eq!(on_document_thread(live_objects), before + 8);
    let finalisers: Vec<_> = raws
        .into_iter()
        .map(|raw| thread::spawn(move || unsafe { margen_test_object_release_later(raw as *mut margen_test_object) }))
        .collect();
    for finaliser in finalisers {
        finaliser.join().unwrap();
    }
    assert_eq!(testing::pending_releases(), 8, "queued, not run, and nobody waited");
    assert_eq!(on_document_thread(live_objects), before + 8);
    // A drain is a call like the others: this thread is not the document thread, and it may make it.
    assert_eq!(margen_abi::drain_release_queue(), 8);
    assert_eq!(on_document_thread(live_objects), before);
}

/// Not a test of behaviour: it measures what a call costs on and off the document thread and prints it (run with
/// `--nocapture`; the numbers are recorded in docs/BINDINGS.md). It fails only if a hand-over takes a millisecond.
#[test]
fn what_a_call_costs_on_and_off_the_document_thread() {
    let _turn = turn();
    let object = new_object("measured").unwrap();
    const ROUNDS: u32 = 20_000;
    let per_call = |object: &TestObject| {
        let mut best = f64::MAX;
        for _ in 0..5 {
            let start = Instant::now();
            for _ in 0..ROUNDS {
                std::hint::black_box(ref_count(object));
            }
            best = best.min(start.elapsed().as_nanos() as f64 / f64::from(ROUNDS));
        }
        best
    };
    let on = on_document_thread(|| per_call(&object));
    let off = per_call(&object);
    println!("margen-abi per call: on the document thread {on:.0} ns, from another thread {off:.0} ns ({:.0}x)", off / on);
    assert!(off < 1_000_000.0, "a hand-over takes {off} ns");
}

/// Fails instead of hanging when `f` never returns: a deadlock shows as this message.
fn within_a_minute<R: Send + 'static>(f: impl FnOnce() -> R + Send + 'static) -> R {
    let (sender, receiver) = std::sync::mpsc::channel();
    thread::spawn(move || sender.send(f()));
    receiver.recv_timeout(std::time::Duration::from_secs(60)).expect("the call returned: no deadlock")
}

/// Rust crates reach the engine through `margen_wtf::engine::run`, whose queue the document thread does not read while
/// it waits for a callback. From inside one, the job has to go to the waiting document thread directly.
#[test]
fn rust_work_asked_for_inside_a_callback_reaches_the_engine_thread() {
    let _turn = turn();
    let seen = within_a_minute(|| {
        let object = new_object("reentry").unwrap();
        let seen = Arc::new(Mutex::new(Vec::new()));
        let log = seen.clone();
        set_callback(&object, move |target, value| {
            log.lock().unwrap().push((value, thread::current().id()));
            if value != 1 {
                return;
            }
            let (there, document) = margen_wtf::engine::run(|| {
                // A callback caused by Rust work asked for here still runs on the thread that asked.
                fire(target, 2).unwrap();
                (margen_abi::is_document_thread(), thread::current().id())
            });
            assert!(there);
            log.lock().unwrap().push((3, document));
        });
        fire(&object, 1).unwrap();
        clear_callback(&object);
        let caller = thread::current().id();
        let seen = seen.lock().unwrap().clone();
        seen.into_iter().map(|(value, id)| (value, id == caller)).collect::<Vec<_>>()
    });
    assert_eq!(seen, [(1, true), (2, true), (3, false)], "both callbacks on the caller's thread, the job on the engine's");
}

#[test]
fn a_job_started_inside_a_callback_has_its_callbacks_on_the_document_thread() {
    let _turn = turn();
    let seen = within_a_minute(|| {
        let object = new_object("nested job").unwrap();
        let seen = Arc::new(Mutex::new(Vec::new()));
        let log = seen.clone();
        set_callback(&object, move |target, value| {
            log.lock().unwrap().push((value, margen_abi::is_document_thread()));
            if value != 1 {
                return;
            }
            margen_abi::run_on_document_thread(|| fire(target, 2).unwrap()).expect("the job runs");
            // Back in the outer call, callbacks are the caller's again.
            fire(target, 3).unwrap();
        });
        fire(&object, 1).unwrap();
        clear_callback(&object);
        let seen = seen.lock().unwrap().clone();
        seen
    });
    assert_eq!(seen, [(1, false), (2, true), (3, false)]);
}

#[test]
fn a_job_posted_from_the_document_thread_runs_after_the_current_one() {
    let _turn = turn();
    let order = within_a_minute(|| {
        let order = Arc::new(Mutex::new(Vec::new()));
        let (first, second) = (order.clone(), order.clone());
        let (sender, receiver) = std::sync::mpsc::channel();
        margen_abi::run_on_document_thread(move || {
            assert!(margen_abi::post_to_document_thread(move || {
                second.lock().unwrap().push("posted");
                sender.send(()).unwrap();
            }));
            first.lock().unwrap().push("poster");
        })
        .expect("the job runs");
        receiver.recv().unwrap();
        let order = order.lock().unwrap().clone();
        order
    });
    assert_eq!(order, ["poster", "posted"], "post returns at once, on the document thread too");
}
