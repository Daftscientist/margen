//! WebKit's WTF library, built standalone on the system allocator, plus the WebCore globals every layer needs:
//! per-thread data, timers, PAL's text encodings and the common atom strings.
//!
//! This crate exists to be linked by other Margen native crates (they read `DEP_MARGEN_WTF_ROOTS` for the
//! headers). It has no Rust API of its own; its tests drive the C++ through the small C interface in
//! `shim/webcore_base_ffi.cpp`.

/// True when the native library is linked in (always).
pub const LINKED: bool = true;
