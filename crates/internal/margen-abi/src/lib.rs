//! The runtime every Margen C binding is built on, and its Rust side.
//!
//! Margen exports the web APIs (DOM, CSSOM, events, observers) as plain C functions, generated from WebKit's
//! WebIDL. This crate is what all of those functions share, defined once in [`include/margen/abi.h`]:
//!
//! | Piece | C | Rust |
//! |---|---|---|
//! | Objects | opaque handles; `retain` / `release`; every returned handle is a new reference | [`Handle`], [`Interface`] |
//! | Strings | `margen_str` (borrowed, in), `margen_string` (owned, out), UTF-8 with a length | [`Str`], [`OwnedString`], [`StrSlice`], [`StringArray`] |
//! | Errors | `margen_status` codes, the thread's last error name and message | [`check`], [`DomException`], [`ErrorCode`] |
//! | Callbacks | `{ invoke, user_data, free_user_data }` | [`callback`] |
//! | Threads | calls from any thread, handed to the document thread; callbacks on the calling thread; the release queue | [`run_on_document_thread`], [`post_to_document_thread`], [`release_later`], [`drain_release_queue`] |
//! | Version | `margen_abi_version()` | [`check_abi_version`] |
//! | Test support | counters of live objects and strings, queued releases and wrong-thread calls | [`testing`] |
//!
//! The C++ side, `include/margen/abi_glue.h`, gives the glue that implements those functions conversions
//! between these types and WebKit's (`WTF::String`, `Ref`, `RefCounted`). Crates that export C functions include
//! both headers through `DEP_MARGEN_ABI_INCLUDE`. Nothing here names a type of any one crate.
//!
//! The rules behind every choice are in the bindings design (`docs/BINDINGS.md`).
//!
//! [`include/margen/abi.h`]: https://github.com/Daftscientist/margen/blob/main/crates/margen-abi/include/margen/abi.h

#![no_std]

extern crate alloc;

// The runtime is C++ on top of WTF; make sure WTF's static library is part of every link.
extern crate margen_wtf;

pub mod callback;
mod engine_link;
mod error;
mod handle;
mod string;
pub mod sys;
pub mod testing;

use core::ffi::c_void;
use core::fmt;
use margen_platform::thread::{catch_panic, resume_panic, PanicPayload};

pub use error::{check, set_last_error, status_name, DomException, ErrorCode};
pub use handle::{Handle, Interface};
pub use string::{with_str_slice, OwnedString, Str, StrSlice, StringArray};

/// The ABI version these Rust declarations were written for (`MARGEN_ABI_VERSION`).
pub const ABI_VERSION: u32 = sys::MARGEN_ABI_VERSION;

/// The ABI version of the linked library (`margen_abi_version`).
pub fn abi_version() -> u32 {
    // SAFETY: a plain call.
    unsafe { sys::margen_abi_version() }
}

/// The linked library speaks a different ABI version than these declarations.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct AbiVersionMismatch {
    pub expected: u32,
    pub linked: u32,
}

impl fmt::Display for AbiVersionMismatch {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "Margen ABI version mismatch: bindings expect {}, library has {}", self.expected, self.linked)
    }
}

impl core::error::Error for AbiVersionMismatch {}

/// Check once, at start-up, that the linked library has the ABI these bindings were generated for.
pub fn check_abi_version() -> Result<(), AbiVersionMismatch> {
    let linked = abi_version();
    if linked == ABI_VERSION {
        Ok(())
    } else {
        Err(AbiVersionMismatch { expected: ABI_VERSION, linked })
    }
}

/// Make the calling thread the document thread, unless one has been chosen already. Returns true if the calling
/// thread is the document thread.
///
/// Programs normally do not need this: the first call from any thread starts the engine thread (`margen_wtf::engine`),
/// which is WebKit's main thread and so the document thread, and calls from every other thread are handed to it. A
/// thread that calls this takes the engine for itself instead: calls on it cost no hand-over, and calls from every
/// other thread fail with `InvalidStateError` (see "Threads" in `margen/abi.h`).
pub fn init_document_thread() -> bool {
    // SAFETY: a plain call, safe from any thread.
    unsafe { sys::margen_init_document_thread() }
}

/// True if the calling thread is the document thread.
pub fn is_document_thread() -> bool {
    // SAFETY: a plain call, safe from any thread.
    unsafe { sys::margen_is_document_thread() }
}

/// Runs `job` on the document thread and returns its result, waiting for it when called from another thread. Inside
/// `job` every call is direct, and the callbacks the job causes run on the document thread too: this is how many calls
/// cost one hand-over (`window.batch`). `None`, without running `job`, when the document thread cannot run it (see
/// [`init_document_thread`]). A panic in `job` is resumed on the calling thread, as a scoped thread's would be.
pub fn run_on_document_thread<R: Send>(job: impl FnOnce() -> R + Send) -> Option<R> {
    struct Slot<F, R> {
        job: Option<F>,
        result: Option<Result<R, PanicPayload>>,
    }
    unsafe extern "C" fn run<F: FnOnce() -> R, R>(context: *mut c_void) {
        let slot = &mut *context.cast::<Slot<F, R>>();
        let job = slot.job.take().expect("a job runs once");
        // A panic must not unwind into the engine: it is carried back to the caller.
        slot.result = Some(catch_panic(job));
    }
    // The function that runs a slot of this job's type (the type of a closure cannot be written out).
    fn runner<F: FnOnce() -> R, R>(_: &Slot<F, R>) -> unsafe extern "C" fn(*mut c_void) {
        run::<F, R>
    }
    let mut slot = Slot { job: Some(job), result: None };
    let function = runner(&slot);
    // SAFETY: `slot` outlives the call, which waits for the job; the job runs once, on one thread at a time.
    let ran = unsafe { sys::margen_run_on_document_thread(Some(function), (&mut slot as *mut Slot<_, R>).cast()) };
    match slot.result.filter(|_| ran) {
        Some(Ok(value)) => Some(value),
        Some(Err(payload)) => resume_panic(payload),
        None => None,
    }
}

/// Queues `job` for the document thread and returns at once. False, with nothing queued, when the document thread
/// cannot run it (see [`init_document_thread`]). A panic in `job` is reported by the panic hook and ends that job only.
pub fn post_to_document_thread<F: FnOnce() + Send + 'static>(job: F) -> bool {
    unsafe extern "C" fn run<F: FnOnce()>(context: *mut c_void) {
        let job = alloc::boxed::Box::from_raw(context.cast::<F>());
        // Nobody waits for the job, so there is nobody to resume a panic on; it must not unwind into the engine.
        let _ = catch_panic(job);
    }
    let boxed = alloc::boxed::Box::into_raw(alloc::boxed::Box::new(job));
    // SAFETY: the job is boxed and freed by `run`, which the engine calls once if it accepts the job.
    let queued = unsafe { sys::margen_post_to_document_thread(Some(run::<F>), boxed.cast()) };
    if !queued {
        // SAFETY: a refused job is not run, so the box is still ours.
        drop(unsafe { alloc::boxed::Box::from_raw(boxed) });
    }
    queued
}

/// Queue `release(handle)` to run on the document thread at the next [`drain_release_queue`]. Safe from any
/// thread, and never waits: this is how a language whose finalisers run elsewhere gives its references back.
///
/// # Safety
/// `release` must be a function that releases one reference of `handle`, and the caller must own that reference.
pub unsafe fn release_later(handle: *mut c_void, release: unsafe extern "C" fn(handle: *mut c_void)) {
    sys::margen_release_later(handle, Some(release))
}

/// Run every queued release, on the document thread, and return how many ran. Like every call it may be made from
/// any thread.
pub fn drain_release_queue() -> usize {
    // SAFETY: a call like any other; it is handed to the document thread when made elsewhere.
    unsafe { sys::margen_drain_release_queue() }
}
