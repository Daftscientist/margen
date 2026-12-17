//! The Skia graphics library, built once for the crates that draw or measure text.
//!
//! Building this crate compiles Skia from the engine's own copy with the engine's configuration (CPU raster, fonts
//! through fontconfig and FreeType) into one static library, `libmargen_skia.a`, and links the system libraries it
//! needs. Crates whose C++ uses Skia depend on this crate and read what its build script publishes:
//!
//! | Variable | What it holds |
//! |---|---|
//! | `DEP_MARGEN_SKIA_INCLUDE` | Include directories, for both `<skia/core/SkCanvas.h>` and `"include/core/SkCanvas.h"` |
//! | `DEP_MARGEN_SKIA_DEFINES` | Definitions code that includes Skia's headers must be compiled with |
//! | `DEP_MARGEN_SKIA_LIB_DIR` | The directory of `libmargen_skia.a` |
//!
//! `margen_build::use_published_headers(&mut build, "margen_skia")` applies the first two to a `cc::Build`. A crate
//! whose Rust code names this crate (`extern crate margen_skia;`) links the library and its system libraries.
//!
//! The Rust API is small on purpose: [`probe`] exercises the built library end to end (draw and read back, match a
//! font and measure a glyph), so a host or a dependent can check its Skia build. The painting and font crates use
//! Skia from their own C++.

pub mod probe;
