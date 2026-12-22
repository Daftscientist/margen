//! Threads, thread-local slots, locks and condition variables from the std host, used from several threads.

use std::ffi::c_void;
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::Arc;
use std::time::{Duration, Instant};

use margen_platform::sync::{Condvar, Mutex};
use margen_platform::{thread, tls, JoinError, TlsKey};
// Naming the crate links it, and linking it installs it (auto-install).
use margen_host_std as _;

#[test]
fn spawn_join_and_ids() {
    let main_id = thread::current_id();
    assert_ne!(main_id, 0);
    assert_eq!(thread::current_id(), main_id, "stable on a thread");
    let seen = Arc::new(std::sync::Mutex::new(Vec::new()));
    let handles: Vec<_> = (0..4)
        .map(|_| {
            let seen = seen.clone();
            thread::spawn(0, Box::new(move || seen.lock().unwrap().push(thread::current_id()))).unwrap()
        })
        .collect();
    for handle in handles {
        thread::join(handle).unwrap();
    }
    let mut ids = seen.lock().unwrap().clone();
    ids.push(main_id);
    ids.sort();
    ids.dedup();
    assert_eq!(ids.len(), 5, "every thread has its own number");
}

#[test]
fn join_reports_a_panic_and_unknown_handles() {
    let handle = thread::spawn(0, Box::new(|| panic!("on purpose"))).unwrap();
    assert_eq!(thread::join(handle), Err(JoinError::Abnormal));
    assert_eq!(thread::join(handle), Err(JoinError::UnknownThread), "a joined thread is forgotten");
}

#[test]
fn detached_threads_run_on() {
    let done = Arc::new(AtomicUsize::new(0));
    let flag = done.clone();
    let handle = thread::spawn(0, Box::new(move || {
        flag.store(1, Ordering::SeqCst);
    }))
    .unwrap();
    thread::detach(handle);
    let start = Instant::now();
    while done.load(Ordering::SeqCst) == 0 {
        assert!(start.elapsed() < Duration::from_secs(10));
        thread::yield_now();
    }
    assert_eq!(thread::join(handle), Err(JoinError::UnknownThread));
}

static DESTROYED: AtomicUsize = AtomicUsize::new(0);
static mut REARMING_KEY: TlsKey = TlsKey(u32::MAX);

/// Counts each call; the first time, stores a value again (as WTF's Thread does, to be destroyed last).
unsafe extern "C" fn count_and_rearm(value: *mut c_void) {
    let calls = DESTROYED.fetch_add(1, Ordering::SeqCst);
    if calls == 0 {
        tls::set(unsafe { REARMING_KEY }, value);
    }
}

#[test]
fn slot_destructors_run_again_when_a_value_is_stored_again() {
    let key = tls::create(Some(count_and_rearm)).unwrap();
    unsafe { REARMING_KEY = key };
    let other = tls::create(None).unwrap();
    assert_ne!(key, other);
    let handle = thread::spawn(0, Box::new(move || {
        assert!(tls::get(key).is_null());
        tls::set(key, 0x1234 as *mut c_void);
        tls::set(other, 0x99 as *mut c_void);
        assert_eq!(tls::get(key) as usize, 0x1234);
    }))
    .unwrap();
    thread::join(handle).unwrap();
    assert_eq!(DESTROYED.load(Ordering::SeqCst), 2, "destroyed, stored again, destroyed again");
    assert!(tls::get(key).is_null(), "values are per thread");
}

#[test]
fn mutex_excludes_and_condvar_wakes() {
    struct Shared {
        counter: Mutex<u64>,
        changed: Condvar,
    }
    let shared = Arc::new(Shared { counter: Mutex::new(0), changed: Condvar::new() });
    let workers: Vec<_> = (0..8)
        .map(|_| {
            let shared = shared.clone();
            thread::spawn(0, Box::new(move || {
                for _ in 0..1000 {
                    *shared.counter.lock() += 1;
                }
                shared.changed.notify_all();
            }))
            .unwrap()
        })
        .collect();
    let mut counter = shared.counter.lock();
    while *counter < 8000 {
        counter = shared.changed.wait(counter);
    }
    assert_eq!(*counter, 8000);
    drop(counter);
    for worker in workers {
        thread::join(worker).unwrap();
    }
}

#[test]
fn condvar_timeout() {
    let mutex = Mutex::new(());
    let condvar = Condvar::new();
    let start = Instant::now();
    // A wait may end with no notification (`RawCondvar`), so wait again until one reports the timeout. That wait may end
    // a clock tick early (about 16 ms on Windows).
    let mut guard = mutex.lock();
    loop {
        let (again, notified) = condvar.wait_timeout(guard, 100_000_000);
        guard = again;
        if !notified {
            break;
        }
        assert!(start.elapsed() < Duration::from_secs(10), "every wait reported a notification that nobody sent");
    }
    assert!(start.elapsed() >= Duration::from_millis(80));
}

#[test]
fn try_lock_from_another_thread() {
    let mutex = Arc::new(Mutex::new(()));
    let guard = mutex.lock();
    let other = mutex.clone();
    let handle = thread::spawn(0, Box::new(move || assert!(other.try_lock().is_none()))).unwrap();
    thread::join(handle).unwrap();
    drop(guard);
    assert!(mutex.try_lock().is_some());
}
