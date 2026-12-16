//! WebKit's WTF library, built standalone on the system allocator, and the host-driven run loop.
//!
//! Most of this crate exists to be linked by other Margen native crates (they read `DEP_MARGEN_WTF_ROOTS`
//! for the headers). Its Rust API is the run loop that WebKit's timers and main-thread work run on, which
//! the application drives: see [`HostLoop`].

mod host_loop;

pub use host_loop::{AttachError, Dispatcher, HostLoop, Timer};

/// True when the native library is linked in (always).
pub const LINKED: bool = true;
