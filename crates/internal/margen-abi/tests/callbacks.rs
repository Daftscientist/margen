//! Callbacks: closures called on the document thread with borrowed arguments, freed exactly once, re-entrant,
//! and never unwinding into the engine.
mod common;
use common::*;
use std::sync::atomic::{AtomicBool, AtomicU32, Ordering};
use std::sync::{Arc, Mutex};

/// Counts how many times it is dropped (that is, how many times the engine freed the user data).
struct DropCounter(Arc<AtomicU32>);

impl Drop for DropCounter {
    fn drop(&mut self) {
        self.0.fetch_add(1, Ordering::SeqCst);
    }
}

#[test]
fn closure_receives_arguments() {
    on_document_thread(|| {
        let object = new_object("target").unwrap();
        let seen = Arc::new(Mutex::new(Vec::new()));
        let record = seen.clone();
        set_callback(&object, move |target, value| {
            assert!(margen_abi::is_document_thread());
            record.lock().unwrap().push((name(target), value));
        });
        fire(&object, 1).unwrap();
        fire(&object, -2).unwrap();
        assert_eq!(*seen.lock().unwrap(), [("target".to_owned(), 1), ("target".to_owned(), -2)]);
    });
}

#[test]
fn the_object_argument_is_the_same_object() {
    on_document_thread(|| {
        let object = new_object("target").unwrap();
        let expected = object.clone();
        let matched = Arc::new(AtomicBool::new(false));
        let flag = matched.clone();
        set_callback(&object, move |target, _| flag.store(*target == expected, Ordering::SeqCst));
        fire(&object, 0).unwrap();
        assert!(matched.load(Ordering::SeqCst));
    });
}

#[test]
fn user_data_is_freed_once_when_replaced() {
    on_document_thread(|| {
        let object = new_object("target").unwrap();
        let drops = Arc::new(AtomicU32::new(0));
        let counter = DropCounter(drops.clone());
        set_callback(&object, move |_, _| {
            let _ = &counter;
        });
        fire(&object, 1).unwrap();
        assert_eq!(drops.load(Ordering::SeqCst), 0);
        set_callback(&object, |_, _| {});
        assert_eq!(drops.load(Ordering::SeqCst), 1);
        clear_callback(&object);
        assert_eq!(drops.load(Ordering::SeqCst), 1);
    });
}

#[test]
fn user_data_is_freed_when_the_object_goes() {
    on_document_thread(|| {
        let drops = Arc::new(AtomicU32::new(0));
        let object = new_object("target").unwrap();
        let counter = DropCounter(drops.clone());
        set_callback(&object, move |_, _| {
            let _ = &counter;
        });
        let other_reference = object.clone();
        drop(object);
        assert_eq!(drops.load(Ordering::SeqCst), 0, "still referenced");
        drop(other_reference);
        assert_eq!(drops.load(Ordering::SeqCst), 1);
    });
}

#[test]
fn callbacks_can_reenter_the_engine() {
    on_document_thread(|| {
        let object = new_object("target").unwrap();
        let drops = Arc::new(AtomicU32::new(0));
        let counter = DropCounter(drops.clone());
        let depth = Arc::new(AtomicU32::new(0));
        let observed = depth.clone();
        set_callback(&object, move |target, value| {
            let _ = &counter;
            observed.fetch_add(1, Ordering::SeqCst);
            // Re-enter: rename the object, fire again (nested), then remove this very callback.
            set_name(target, &format!("renamed{value}")).unwrap();
            if value > 0 {
                fire(target, value - 1).unwrap();
            } else {
                clear_callback(target);
            }
        });
        fire(&object, 2).unwrap();
        assert_eq!(depth.load(Ordering::SeqCst), 3);
        assert_eq!(name(&object), "renamed0", "each nested call renamed it after its caller did");
        assert_eq!(drops.load(Ordering::SeqCst), 1, "cleared from inside, freed once the outermost call returned");
        assert!(fire(&object, 0).is_err());
    });
}

/// Run in a child process by `a_panicking_callback_aborts`.
#[test]
fn panic_child() {
    if std::env::var_os("MARGEN_ABI_PANIC_CHILD").is_none() {
        return;
    }
    on_document_thread(|| {
        let object = new_object("target").unwrap();
        set_callback(&object, |_, _| panic!("deliberate panic"));
        let _ = fire(&object, 1);
        unreachable!("the process aborts before this");
    });
}

#[test]
fn a_panicking_callback_aborts() {
    let output = std::process::Command::new(std::env::current_exe().unwrap())
        .args(["--exact", "panic_child", "--nocapture", "--test-threads=1"])
        .env("MARGEN_ABI_PANIC_CHILD", "1")
        .output()
        .unwrap();
    assert!(!output.status.success(), "the child must not succeed");
    let stderr = String::from_utf8_lossy(&output.stderr);
    assert!(
        stderr.contains("margen: panic in a callback, which cannot unwind into the engine: deliberate panic"),
        "unexpected stderr: {stderr}"
    );
}
