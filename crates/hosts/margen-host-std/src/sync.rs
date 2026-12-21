//! A mutex that can be locked and unlocked in separate calls, and a condition variable that works with it, on
//! `std::sync`.
//!
//! `std::sync::Mutex` is locked through a guard, but the engine (C++ in particular) locks and unlocks in separate
//! calls, so the lock here is a flag guarded by a `std` mutex, with a `std` condition variable for the threads
//! waiting for it.

use std::sync::{Condvar, Mutex, MutexGuard, PoisonError};
use std::time::Duration;

use margen_platform::{RawCondvar, RawMutex};

fn lock<T>(mutex: &Mutex<T>) -> MutexGuard<'_, T> {
    // A panic while the inner lock is held cannot leave the flag or counter half-written.
    mutex.lock().unwrap_or_else(PoisonError::into_inner)
}

pub(crate) struct StdMutex {
    held: Mutex<bool>,
    freed: Condvar,
}

impl StdMutex {
    pub(crate) fn new() -> Self {
        StdMutex { held: Mutex::new(false), freed: Condvar::new() }
    }
}

// SAFETY: `held` is only flipped from false to true under the inner lock, and back by the holder; the inner lock
// orders the memory effects of one holder before the next.
unsafe impl RawMutex for StdMutex {
    fn lock(&self) {
        let mut held = lock(&self.held);
        while *held {
            held = self.freed.wait(held).unwrap_or_else(PoisonError::into_inner);
        }
        *held = true;
    }

    fn try_lock(&self) -> bool {
        let mut held = lock(&self.held);
        !std::mem::replace(&mut *held, true)
    }

    unsafe fn unlock(&self) {
        *lock(&self.held) = false;
        self.freed.notify_one();
    }
}

pub(crate) struct StdCondvar {
    /// Counts notifications, so a waiter can tell a notification from a timeout.
    notifications: Mutex<u64>,
    condvar: Condvar,
}

impl StdCondvar {
    pub(crate) fn new() -> Self {
        StdCondvar { notifications: Mutex::new(0), condvar: Condvar::new() }
    }
}

impl RawCondvar for StdCondvar {
    unsafe fn wait(&self, mutex: &dyn RawMutex, timeout_nanos: Option<u64>) -> bool {
        // The counter's lock is taken before the caller's mutex is freed, and freed only inside the wait, so a
        // notification sent after the caller's mutex is freed always finds this thread waiting.
        let count = lock(&self.notifications);
        let before = *count;
        // SAFETY: the caller holds the mutex.
        unsafe { mutex.unlock() };
        let notified = match timeout_nanos {
            None => {
                drop(self.condvar.wait(count).unwrap_or_else(PoisonError::into_inner));
                true
            }
            Some(nanos) => {
                let (count, result) =
                    self.condvar.wait_timeout(count, Duration::from_nanos(nanos)).unwrap_or_else(PoisonError::into_inner);
                !result.timed_out() || *count != before
            }
        };
        mutex.lock();
        notified
    }

    fn notify_one(&self) {
        *lock(&self.notifications) += 1;
        self.condvar.notify_one();
    }

    fn notify_all(&self) {
        *lock(&self.notifications) += 1;
        self.condvar.notify_all();
    }
}
