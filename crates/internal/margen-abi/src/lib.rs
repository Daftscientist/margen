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
//! | Threads | the document thread, the release queue | [`init_document_thread`], [`release_later`], [`drain_release_queue`] |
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
mod error;
mod handle;
mod string;
pub mod sys;
pub mod testing;

use core::ffi::c_void;
use core::fmt;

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
/// thread is the document thread. Every engine call, every release and every callback happens on it.
///
/// The document thread is WebKit's main thread. In a program that uses the Margen crates' Rust APIs, that is the
/// process's engine thread ([`margen_wtf::engine`]): call this (and the engine) inside [`margen_wtf::engine::run`].
pub fn init_document_thread() -> bool {
    // SAFETY: a plain call, safe from any thread.
    unsafe { sys::margen_init_document_thread() }
}

/// True if the calling thread is the document thread.
pub fn is_document_thread() -> bool {
    // SAFETY: a plain call, safe from any thread.
    unsafe { sys::margen_is_document_thread() }
}

/// Queue `release(handle)` to run on the document thread at the next [`drain_release_queue`]. Safe from any
/// thread: this is how a language whose finalisers run elsewhere gives its references back.
///
/// # Safety
/// `release` must be a function that releases one reference of `handle`, and the caller must own that reference.
pub unsafe fn release_later(handle: *mut c_void, release: unsafe extern "C" fn(handle: *mut c_void)) {
    sys::margen_release_later(handle, Some(release))
}

/// Run every queued release, on the document thread, and return how many ran.
pub fn drain_release_queue() -> usize {
    debug_assert!(is_document_thread(), "drain_release_queue must run on the document thread");
    // SAFETY: called on the document thread.
    unsafe { sys::margen_drain_release_queue() }
}
