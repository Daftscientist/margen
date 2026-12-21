//! Tests that use several Margen crates' Rust APIs in one program.
//!
//! Every crate whose native code touches WebKit's thread-bound state (atom strings, the name tables, documents) runs
//! it on the process's one engine thread, [`margen_wtf::engine`]. The tests under `tests/` check that this holds when
//! the crates meet in one program: they parse CSS, look up names, decode images, shape text, build and parse DOM trees
//! and drive the render stage contract side by side, from many threads, in either order, and from inside the run loop
//! the host drives.
//!
//! The crate has no API; its dependencies are dev-dependencies, so building it links nothing.
