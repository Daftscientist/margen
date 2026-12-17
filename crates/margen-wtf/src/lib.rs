//! WebKit's WTF library, built standalone on the system allocator, the host-driven run loop, and the WebCore
//! globals every layer needs: per-thread data, timers, PAL's text encodings and the common atom strings.
//!
//! Most of this crate exists to be linked by other Margen native crates (they read `DEP_MARGEN_WTF_ROOTS`
//! for the headers). Its Rust API is the run loop that WebKit's timers and main-thread work run on, which
//! the application drives: see [`HostLoop`]. The WebCore and PAL globals have no Rust API; the crate's tests
//! drive them through the small C interface in `shim/webcore_base_ffi.cpp`.

mod host_loop;

pub use host_loop::{Activity, AttachError, Dispatcher, HostLoop, Observer, Timer};

/// True when the native library is linked in (always).
pub const LINKED: bool = true;
