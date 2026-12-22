//! Blocking locks and condition variables from the host, and safe Rust wrappers over them.
//!
//! The raw objects ([`RawMutex`], [`RawCondvar`]) are what a host implements and what C++ gets through the C
//! header. [`Mutex`] and [`Condvar`] wrap them for Rust code in the engine; both can be created in a `static`
//! and ask the host for their raw object on first use. [`Once`] and [`OnceLock`] are one-time initialisation on
//! top of them, for code that would otherwise use `std::sync::Once` and `std::sync::OnceLock`.

use alloc::boxed::Box;
use core::cell::UnsafeCell;
use core::fmt;
use core::mem::MaybeUninit;
use core::ops::{Deref, DerefMut};
use core::ptr;
use core::sync::atomic::{AtomicPtr, AtomicU8, Ordering};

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

/// A one-time initialisation: [`call_once`](Self::call_once) runs its function the first time only, and every
/// caller returns once that has finished. The counterpart of `std::sync::Once`, on the host's locks.
///
/// If the function panics, the `Once` is *poisoned*: later calls panic too, rather than run the function again
/// over a half-finished initialisation.
pub struct Once {
    state: AtomicU8,
    // Serialises the first callers; the host's lock is created only if a call finds the work not done.
    lock: Mutex<()>,
}

const INCOMPLETE: u8 = 0;
const RUNNING: u8 = 1;
const COMPLETE: u8 = 2;
const POISONED: u8 = 3;

impl Once {
    /// A `Once` that has not run.
    pub const fn new() -> Self {
        Once { state: AtomicU8::new(INCOMPLETE), lock: Mutex::new(()) }
    }

    /// Whether a call has finished running the function.
    pub fn is_completed(&self) -> bool {
        self.state.load(Ordering::Acquire) == COMPLETE
    }

    /// Runs `function` unless a call has already run it; waits while another thread runs it.
    ///
    /// # Panics
    /// If an earlier call's function panicked, or `function` panics.
    pub fn call_once(&self, function: impl FnOnce()) {
        self.run(function, true);
    }

    /// As [`call_once`](Self::call_once), but a panic leaves the `Once` as if never called, so a later call tries
    /// again (what `std::sync::OnceLock` does for its initialiser).
    fn call_once_retrying(&self, function: impl FnOnce()) {
        self.run(function, false);
    }

    fn run(&self, function: impl FnOnce(), poison: bool) {
        if self.is_completed() {
            return;
        }
        let _serialised = self.lock.lock();
        match self.state.load(Ordering::Acquire) {
            COMPLETE => return,
            POISONED => panic!("margen-platform: a Once whose function panicked was used again"),
            _ => {}
        }
        self.state.store(RUNNING, Ordering::Relaxed);
        // Sets the state the panic leaves behind, unless the function returned.
        struct OnPanic<'a>(&'a AtomicU8, u8);
        impl Drop for OnPanic<'_> {
            fn drop(&mut self) {
                self.0.store(self.1, Ordering::Release);
            }
        }
        let on_panic = OnPanic(&self.state, if poison { POISONED } else { INCOMPLETE });
        function();
        core::mem::forget(on_panic);
        self.state.store(COMPLETE, Ordering::Release);
    }
}

impl Default for Once {
    fn default() -> Self {
        Self::new()
    }
}

impl fmt::Debug for Once {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.debug_struct("Once").field("completed", &self.is_completed()).finish()
    }
}

/// A value set once, then shared: the counterpart of `std::sync::OnceLock`, on [`Once`]. If the initialiser
/// of [`get_or_init`](Self::get_or_init) panics, the cell stays empty and a later call tries again.
pub struct OnceLock<T> {
    once: Once,
    value: UnsafeCell<MaybeUninit<T>>,
}

// SAFETY: the value is written once, under the Once, before any reader can see it (is_completed is an acquire
// load of the state the writer released); afterwards it is only read. Sharing it needs T: Sync, and setting it
// from another thread moves a T there, so T: Send.
unsafe impl<T: Send + Sync> Sync for OnceLock<T> {}
// SAFETY: moving the cell moves the T it may hold.
unsafe impl<T: Send> Send for OnceLock<T> {}

impl<T> OnceLock<T> {
    /// An empty cell.
    pub const fn new() -> Self {
        OnceLock { once: Once::new(), value: UnsafeCell::new(MaybeUninit::uninit()) }
    }

    /// The value, if it has been set.
    pub fn get(&self) -> Option<&T> {
        if self.once.is_completed() {
            // SAFETY: completed means written, and never written again.
            Some(unsafe { (*self.value.get()).assume_init_ref() })
        } else {
            None
        }
    }

    /// The value, set first with `initialize` if the cell is empty. Waits while another thread sets it.
    pub fn get_or_init(&self, initialize: impl FnOnce() -> T) -> &T {
        self.once.call_once_retrying(|| {
            let value = initialize();
            // SAFETY: inside the Once, so no other thread reads or writes the cell now.
            unsafe { (*self.value.get()).write(value) };
        });
        self.get().expect("margen-platform: OnceLock set without a value")
    }

    /// Sets the value if the cell is empty; gives `value` back if it was set already.
    pub fn set(&self, value: T) -> Result<(), T> {
        let mut value = Some(value);
        self.once.call_once_retrying(|| {
            let value = value.take().expect("taken once");
            // SAFETY: as in get_or_init.
            unsafe { (*self.value.get()).write(value) };
        });
        match value {
            None => Ok(()),
            Some(value) => Err(value),
        }
    }
}

impl<T> Default for OnceLock<T> {
    fn default() -> Self {
        Self::new()
    }
}

impl<T: fmt::Debug> fmt::Debug for OnceLock<T> {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.debug_tuple("OnceLock").field(&self.get()).finish()
    }
}

impl<T> Drop for OnceLock<T> {
    fn drop(&mut self) {
        if self.once.is_completed() {
            // SAFETY: completed means the value was written, and `self` is its only owner now.
            unsafe { self.value.get_mut().assume_init_drop() };
        }
    }
}
