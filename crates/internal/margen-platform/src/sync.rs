//! Blocking locks and condition variables from the host, and safe Rust wrappers over them.
//!
//! The raw objects ([`RawMutex`], [`RawCondvar`]) are what a host implements and what C++ gets through the C
//! header. [`Mutex`] and [`Condvar`] wrap them for Rust code in the engine; both can be created in a `static`
//! and ask the host for their raw object on first use.

use alloc::boxed::Box;
use core::cell::UnsafeCell;
use core::ops::{Deref, DerefMut};
use core::ptr;
use core::sync::atomic::{AtomicPtr, Ordering};

use crate::{host, single};

/// A mutual-exclusion lock that blocks. Not reentrant: locking it again on the thread that holds it is a bug,
/// which a host may report by stopping the program.
///
/// # Safety
/// An implementation must give mutual exclusion: between a `lock` (or a successful `try_lock`) and the matching
/// `unlock`, no other thread's `lock` returns, and the memory effects of the holder before `unlock` are visible
/// to the next holder.
pub unsafe trait RawMutex: Send + Sync {
    /// Waits until the lock is free and takes it.
    fn lock(&self);

    /// Takes the lock if it is free; `true` if it was taken.
    fn try_lock(&self) -> bool;

    /// Frees the lock.
    ///
    /// # Safety
    /// The calling thread holds it.
    unsafe fn unlock(&self);
}

/// A condition variable: threads wait on it with a [`RawMutex`] held, and are woken by `notify_one` or
/// `notify_all`. A wait may also end with no notification (a spurious wake-up), as with every condition variable.
pub trait RawCondvar: Send + Sync {
    /// Frees `mutex`, waits for a notification or until `timeout_nanos` have passed (`None`: no timeout), and takes
    /// `mutex` again. Returns `false` only when the timeout passed.
    ///
    /// # Safety
    /// The calling thread holds `mutex`, and every thread waiting on this condition variable at once uses the
    /// same mutex.
    unsafe fn wait(&self, mutex: &dyn RawMutex, timeout_nanos: Option<u64>) -> bool;

    /// Wakes one waiting thread, if any.
    fn notify_one(&self);

    /// Wakes every waiting thread.
    fn notify_all(&self);
}

/// A new raw mutex from the host, or the single-threaded one when the host has no threads.
pub fn new_raw_mutex() -> Box<dyn RawMutex> {
    match host().threads() {
        Some(threads) => threads.new_mutex(),
        None => Box::new(single::Mutex::new()),
    }
}

/// A new raw condition variable from the host, or the single-threaded one when the host has no threads.
pub fn new_raw_condvar() -> Box<dyn RawCondvar> {
    match host().threads() {
        Some(threads) => threads.new_condvar(),
        None => Box::new(single::Condvar),
    }
}

/// A slot for a host object created on first use, so that the owner can be built in a `static`.
struct Lazy<T: ?Sized> {
    object: AtomicPtr<Box<T>>,
}

impl<T: ?Sized> Lazy<T> {
    const fn new() -> Self {
        Lazy { object: AtomicPtr::new(ptr::null_mut()) }
    }

    fn get(&self, create: fn() -> Box<T>) -> &T {
        let mut current = self.object.load(Ordering::Acquire);
        if current.is_null() {
            let created = Box::into_raw(Box::new(create()));
            match self.object.compare_exchange(ptr::null_mut(), created, Ordering::AcqRel, Ordering::Acquire) {
                Ok(_) => current = created,
                Err(existing) => {
                    // Another thread created it first: use that one.
                    // SAFETY: `created` came from Box::into_raw above and was never shared.
                    drop(unsafe { Box::from_raw(created) });
                    current = existing;
                }
            }
        }
        // SAFETY: once set, the pointer stays valid until `self` is dropped.
        unsafe { &*current }
    }
}

impl<T: ?Sized> Drop for Lazy<T> {
    fn drop(&mut self) {
        let current = *self.object.get_mut();
        if !current.is_null() {
            // SAFETY: the pointer came from Box::into_raw in `get`, and `self` is its only owner.
            drop(unsafe { Box::from_raw(current) });
        }
    }
}

/// A mutex owning the value it protects, on the host's [`RawMutex`].
pub struct Mutex<T: ?Sized> {
    raw: Lazy<dyn RawMutex>,
    value: UnsafeCell<T>,
}

// SAFETY: the raw mutex gives exclusive access to the value, which may move between threads if T is Send.
unsafe impl<T: ?Sized + Send> Send for Mutex<T> {}
// SAFETY: as above; only one thread at a time reaches the value.
unsafe impl<T: ?Sized + Send> Sync for Mutex<T> {}

impl<T> Mutex<T> {
    /// A new, unlocked mutex. The host's lock is created when it is first locked.
    pub const fn new(value: T) -> Self {
        Mutex { raw: Lazy::new(), value: UnsafeCell::new(value) }
    }

    /// The value, taken out of the mutex.
    pub fn into_inner(self) -> T {
        self.value.into_inner()
    }
}

impl<T: ?Sized> Mutex<T> {
    fn raw(&self) -> &dyn RawMutex {
        self.raw.get(new_raw_mutex)
    }

    /// Waits for the lock and takes it.
    pub fn lock(&self) -> MutexGuard<'_, T> {
        self.raw().lock();
        MutexGuard { mutex: self }
    }

    /// Takes the lock if it is free.
    pub fn try_lock(&self) -> Option<MutexGuard<'_, T>> {
        // Not `then_some`: that would build (and drop, unlocking) a guard when the lock was not taken.
        if self.raw().try_lock() {
            Some(MutexGuard { mutex: self })
        } else {
            None
        }
    }

    /// The value, through a unique reference (no locking needed).
    pub fn get_mut(&mut self) -> &mut T {
        self.value.get_mut()
    }
}

/// The lock of a [`Mutex`], held until this is dropped.
pub struct MutexGuard<'a, T: ?Sized> {
    mutex: &'a Mutex<T>,
}

impl<T: ?Sized> Deref for MutexGuard<'_, T> {
    type Target = T;
    fn deref(&self) -> &T {
        // SAFETY: the guard holds the lock.
        unsafe { &*self.mutex.value.get() }
    }
}

impl<T: ?Sized> DerefMut for MutexGuard<'_, T> {
    fn deref_mut(&mut self) -> &mut T {
        // SAFETY: the guard holds the lock.
        unsafe { &mut *self.mutex.value.get() }
    }
}

impl<T: ?Sized> Drop for MutexGuard<'_, T> {
    fn drop(&mut self) {
        // SAFETY: the guard holds the lock.
        unsafe { self.mutex.raw().unlock() }
    }
}

/// A condition variable for [`Mutex`], on the host's [`RawCondvar`].
pub struct Condvar {
    raw: Lazy<dyn RawCondvar>,
}

impl Condvar {
    /// A new condition variable. The host's object is created when it is first used.
    pub const fn new() -> Self {
        Condvar { raw: Lazy::new() }
    }

    fn raw(&self) -> &dyn RawCondvar {
        self.raw.get(new_raw_condvar)
    }

    /// Frees the guard's lock, waits for a notification (or a spurious wake-up), and takes the lock again.
    pub fn wait<'a, T: ?Sized>(&self, guard: MutexGuard<'a, T>) -> MutexGuard<'a, T> {
        // SAFETY: the guard holds this mutex's lock.
        unsafe { self.raw().wait(guard.mutex.raw(), None) };
        guard
    }

    /// As [`wait`](Self::wait), but for at most `timeout_nanos`; the flag is `false` when the time ran out.
    pub fn wait_timeout<'a, T: ?Sized>(&self, guard: MutexGuard<'a, T>, timeout_nanos: u64) -> (MutexGuard<'a, T>, bool) {
        // SAFETY: the guard holds this mutex's lock.
        let notified = unsafe { self.raw().wait(guard.mutex.raw(), Some(timeout_nanos)) };
        (guard, notified)
    }

    /// Wakes one waiting thread.
    pub fn notify_one(&self) {
        self.raw().notify_one()
    }

    /// Wakes every waiting thread.
    pub fn notify_all(&self) {
        self.raw().notify_all()
    }
}

impl Default for Condvar {
    fn default() -> Self {
        Self::new()
    }
}
