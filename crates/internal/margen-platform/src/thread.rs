//! Threads, when the host has them.

use alloc::boxed::Box;
use core::any::Any;

use crate::sync::{RawCondvar, RawMutex};
use crate::tls::{TlsDestructor, TlsKey};
use crate::host;

/// A thread the host started, until it is joined or detached. The value is the host's own.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub struct ThreadHandle(pub u64);

/// Why a thread could not be started.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SpawnError {
    /// The host has no threads: the engine is single-threaded.
    Unsupported,
    /// The host has threads but could not start one now (out of memory or of thread slots).
    Failed,
}

impl core::fmt::Display for SpawnError {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        f.write_str(match self {
            SpawnError::Unsupported => "the platform host has no threads",
            SpawnError::Failed => "the platform host could not start a thread",
        })
    }
}

/// Why waiting for a thread failed.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum JoinError {
    /// The handle is not a thread that can be joined (already joined or detached, or never started).
    UnknownThread,
    /// The thread ended abnormally (in Rust, it panicked).
    Abnormal,
}

/// Threads, thread-local storage and blocking locks: the part of a host that a single-threaded engine does
/// without (see [`Platform::threads`](crate::Platform::threads)).
pub trait Threads: Sync {
    /// Starts a thread that runs `main`. `stack_size` is the size of its stack in bytes, or 0 for the host's
    /// default. The thread exists until `main` returns; its thread-local values are then destroyed (see
    /// [`tls_create`](Self::tls_create)).
    fn spawn(&self, stack_size: usize, main: Box<dyn FnOnce() + Send>) -> Result<ThreadHandle, SpawnError>;

    /// Waits for a thread to end and forgets its handle.
    fn join(&self, thread: ThreadHandle) -> Result<(), JoinError>;

    /// Forgets a thread's handle; the thread runs on and its resources go when it ends.
    fn detach(&self, thread: ThreadHandle);

    /// A number for the calling thread, unique among the threads alive at once and never 0. Threads the host did
    /// not start (the program's main thread, for example) have one too.
    fn current_id(&self) -> u64;

    /// Lets other threads run.
    fn yield_now(&self);

    /// Creates a thread-local slot, initially null on every thread. When a thread ends, `destructor` (if any) is
    /// called with the thread's value of each slot that is not null, after the slot is set back to null; if a
    /// destructor stores a value again, the destructors run again for those slots, up to 4 rounds in all. `None`
    /// when no more slots can be created.
    fn tls_create(&self, destructor: Option<TlsDestructor>) -> Option<TlsKey>;

    /// Deletes a slot. Its values are not destroyed.
    ///
    /// # Safety
    /// Nothing uses the key afterwards.
    unsafe fn tls_delete(&self, key: TlsKey);

    /// The calling thread's value of a slot.
    fn tls_get(&self, key: TlsKey) -> *mut core::ffi::c_void;

    /// Sets the calling thread's value of a slot.
    fn tls_set(&self, key: TlsKey, value: *mut core::ffi::c_void);

    /// A new, unlocked mutex.
    fn new_mutex(&self) -> Box<dyn RawMutex>;

    /// A new condition variable.
    fn new_condvar(&self) -> Box<dyn RawCondvar>;

    /// Runs `body` and, if it panics, stops the panic there and returns what it carried, so that the engine can
    /// carry a panic from the thread that ran a job back to the thread that asked for it ([`resume_panic`]
    /// (Self::resume_panic) continues it there). A host on Rust's `std` uses `std::panic::catch_unwind`.
    ///
    /// The default catches nothing: `body` runs, and a panic goes on unwinding (or aborts, as the program's panic
    /// strategy says). Override both methods or neither.
    fn catch_panic(&self, body: &mut dyn FnMut()) -> Result<(), PanicPayload> {
        body();
        Ok(())
    }

    /// Continues, on the calling thread, a panic that [`catch_panic`](Self::catch_panic) stopped. A host on Rust's
    /// `std` uses `std::panic::resume_unwind`.
    fn resume_panic(&self, payload: PanicPayload) -> ! {
        drop(payload);
        panic!("margen-platform: a panic was caught on another thread")
    }
}

/// What a panic carried, as [`Threads::catch_panic`] hands it over: the value given to `panic!`.
pub type PanicPayload = Box<dyn Any + Send>;

/// Whether the host has threads.
pub fn available() -> bool {
    host().threads().is_some()
}

/// Starts a thread (see [`Threads::spawn`]). Fails with [`SpawnError::Unsupported`] on a single-threaded host.
pub fn spawn(stack_size: usize, main: Box<dyn FnOnce() + Send>) -> Result<ThreadHandle, SpawnError> {
    match host().threads() {
        Some(threads) => threads.spawn(stack_size, main),
        None => Err(SpawnError::Unsupported),
    }
}

/// Waits for a thread to end (see [`Threads::join`]).
pub fn join(thread: ThreadHandle) -> Result<(), JoinError> {
    match host().threads() {
        Some(threads) => threads.join(thread),
        None => Err(JoinError::UnknownThread),
    }
}

/// Forgets a thread's handle (see [`Threads::detach`]).
pub fn detach(thread: ThreadHandle) {
    if let Some(threads) = host().threads() {
        threads.detach(thread)
    }
}

/// The number of the one thread of a single-threaded engine.
pub const SINGLE_THREAD_ID: u64 = 1;

/// The calling thread's number (see [`Threads::current_id`]). On a single-threaded host it is always
/// [`SINGLE_THREAD_ID`].
pub fn current_id() -> u64 {
    match host().threads() {
        Some(threads) => threads.current_id(),
        None => SINGLE_THREAD_ID,
    }
}

/// Runs `body`; if it panics and the host can catch panics ([`Threads::catch_panic`]), returns what the panic
/// carried instead, to be continued on another thread with [`resume_panic`]. On a single-threaded host, and on a
/// host that does not catch panics, a panic in `body` goes on as usual.
pub fn catch_panic<T>(body: impl FnOnce() -> T) -> Result<T, PanicPayload> {
    let Some(threads) = host().threads() else {
        return Ok(body());
    };
    let mut body = Some(body);
    let mut result = None;
    threads.catch_panic(&mut || {
        if let Some(body) = body.take() {
            result = Some(body());
        }
    })?;
    Ok(result.expect("Threads::catch_panic returned without running its body"))
}

/// Continues a panic that [`catch_panic`] stopped, on the calling thread (see [`Threads::resume_panic`]).
pub fn resume_panic(payload: PanicPayload) -> ! {
    match host().threads() {
        Some(threads) => threads.resume_panic(payload),
        None => {
            drop(payload);
            panic!("margen-platform: a panic was caught on another thread")
        }
    }
}

/// Lets other threads run; nothing on a single-threaded host.
pub fn yield_now() {
    if let Some(threads) = host().threads() {
        threads.yield_now()
    }
}
