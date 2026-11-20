//! WebKit's WTF library, built standalone on the system allocator.
//!
//! This crate exists to be linked by other Margen native crates (they read `DEP_MARGEN_WTF_ROOT` for the
//! headers). It has no Rust API of its own.

/// True when the native library is linked in (always).
pub const LINKED: bool = true;
