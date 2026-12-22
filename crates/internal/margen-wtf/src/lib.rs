//! WebKit's WTF library, built standalone on the system allocator, the host-driven run loop, and the WebCore
//! globals every layer needs: per-thread data, timers, PAL's text encodings and the common atom strings.
//!
//! Most of this crate exists to be linked by other Margen native crates (they read `DEP_MARGEN_WTF_ROOTS`
//! for the headers). Its Rust API has two parts:
//!
//! - the [engine thread](engine): the one thread of the process on which WebKit's code runs. Every crate's
//!   Rust API sends its native calls there with [`engine::run`], and crates declare what they need set up
//!   once on it (name tables, DOM layers) as [`engine::Initializer`]s;
//! - the run loop that WebKit's timers and main-thread work run on, which the application drives: see
//!   [`HostLoop`] and [`engine::run_pending`].
//!
//! The WebCore and PAL globals have no Rust API; the crate's tests drive them through the small C interface
//! in `shim/webcore_base_ffi.cpp`.
//!
//! The crate is `no_std` with `alloc`: its threads, locks and clocks come from [`margen_platform`]. With the
//! default feature `std-host` it links margen-host-std, the ready-made host on Rust's `std`; without it the
//! program installs a host of its own ([`margen_platform::install`]) before using the engine.

#![no_std]

extern crate alloc;

pub mod engine;
mod host_loop;

/// The crate's C functions, generated from `include/margen/wtf.h` (see `margen_build::Ffi`): the engine thread's
/// start, the host-driven run loop and the test support for the WebCore globals. The safe API above is built on
/// them; they are public for the crate's tests and for the crates above that pass these types on.
#[doc(hidden)]
#[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code)]
pub mod sys {
    include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
}

pub use host_loop::{Activity, AttachError, Dispatcher, HostLoop, LoopTime, Observer, Timer};

/// True when the native library is linked in (always).
pub const LINKED: bool = true;
