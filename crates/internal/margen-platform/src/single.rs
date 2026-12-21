//! What the engine uses in place of threads when the host has none.
//!
//! The contract of a single-threaded host is that the engine is used from one thread only. Within that, a lock
//! that is already held when it is taken again can only be the one thread waiting on itself, which would never
//! end, so it stops the program with a message instead; a timed wait lets the time pass through the host's
//! [`idle`](crate::Platform::idle), since no other thread could notify it.
//!
//! Everything here uses atomics rather than plain cells, so a program that breaks the contract and calls in from
//! two threads at once gets wrong answers or a stop, never undefined behaviour.

use core::ffi::c_void;
use core::ptr;
use core::sync::atomic::{AtomicBool, AtomicPtr, Ordering};

use crate::sync::{RawCondvar, RawMutex};
use crate::tls::TlsKey;

/// The lock of a single-threaded engine.
pub(crate) struct Mutex {
    held: AtomicBool,
}

impl Mutex {
    pub(crate) const fn new() -> Self {
        Mutex { held: AtomicBool::new(false) }
    }
}

// SAFETY: `held` gives mutual exclusion: `lock` returns only after flipping it from false to true.
unsafe impl RawMutex for Mutex {
    fn lock(&self) {
        if self.held.swap(true, Ordering::Acquire) {
            panic!(
                "margen-platform: a lock was taken again while held, and the host has no threads, so nothing could \
                 ever free it (or the engine was called from two threads, which a single-threaded host does not allow)"
            );
        }
    }

    fn try_lock(&self) -> bool {
        !self.held.swap(true, Ordering::Acquire)
    }

    unsafe fn unlock(&self) {
        self.held.store(false, Ordering::Release);
    }
}

/// The condition variable of a single-threaded engine: nobody else can notify it.
pub(crate) struct Condvar;

impl RawCondvar for Condvar {
    unsafe fn wait(&self, mutex: &dyn RawMutex, timeout_nanos: Option<u64>) -> bool {
        let Some(nanos) = timeout_nanos else {
            panic!("margen-platform: a wait with no timeout, and the host has no threads, so nothing could ever end it")
        };
        // SAFETY: the caller holds the mutex.
        unsafe { mutex.unlock() };
        crate::host().idle(nanos);
        mutex.lock();
        false
    }

    fn notify_one(&self) {}

    fn notify_all(&self) {}
}

/// How many thread-local slots a single-threaded engine has. WTF uses a handful.
const SLOTS: usize = 128;

/// The thread-local slots of the one thread.
pub(crate) struct Tls {
    used: [AtomicBool; SLOTS],
    values: [AtomicPtr<c_void>; SLOTS],
}

pub(crate) static TLS: Tls = Tls {
    used: [const { AtomicBool::new(false) }; SLOTS],
    values: [const { AtomicPtr::new(ptr::null_mut()) }; SLOTS],
};

impl Tls {
    pub(crate) fn create(&self) -> Option<TlsKey> {
        (0..SLOTS)
            .find(|&slot| self.used[slot].compare_exchange(false, true, Ordering::AcqRel, Ordering::Relaxed).is_ok())
            .map(|slot| {
                self.values[slot].store(ptr::null_mut(), Ordering::Relaxed);
                TlsKey(slot as u32)
            })
    }

    pub(crate) fn delete(&self, key: TlsKey) {
        if let Some(used) = self.used.get(key.0 as usize) {
            used.store(false, Ordering::Release);
        }
    }

    pub(crate) fn get(&self, key: TlsKey) -> *mut c_void {
        self.values.get(key.0 as usize).map_or(ptr::null_mut(), |value| value.load(Ordering::Relaxed))
    }

    pub(crate) fn set(&self, key: TlsKey, value: *mut c_void) {
        if let Some(slot) = self.values.get(key.0 as usize) {
            slot.store(value, Ordering::Relaxed);
        }
    }
}
