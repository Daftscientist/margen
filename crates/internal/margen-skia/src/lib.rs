//! The Skia graphics library, built once for the crates that draw or measure text.
//!
//! The crate holds the engine's copy of Skia (`native/Source/ThirdParty/skia`). Building it compiles Skia with the
//! engine's configuration (CPU raster, fonts through fontconfig and FreeType) into one static library,
//! `libmargen_skia.a`, and links the system libraries it needs. Crates whose C++ uses Skia depend on this crate and
//! read what its build script publishes:
//!
//! | Variable | What it holds |
//! |---|---|
//! | `DEP_MARGEN_SKIA_INCLUDE` | Include directories, for both `<skia/core/SkCanvas.h>` and `"include/core/SkCanvas.h"` |
//! | `DEP_MARGEN_SKIA_DEFINES` | Definitions code that includes Skia's headers must be compiled with |
//! | `DEP_MARGEN_SKIA_LIB_DIR` | The directory of `libmargen_skia.a` |
//!
//! `margen_build::Native::headers("margen_skia")` takes the first two into a crate's build and forwards them to the
//! crates above it (`use_published_headers` applies them to a plain `cc::Build`). A crate whose Rust code names this
//! crate (`extern crate margen_skia;`) links the library and its system libraries.
//!
//! The Rust API is small on purpose: [`probe`] exercises the built library end to end (draw and read back, match a
//! font and measure a glyph), so a host or a dependent can check its Skia build. The painting and font crates use
//! Skia from their own C++.

#![no_std]

extern crate alloc;
// Skia calls the platform host through its C functions; make sure they are part of the link.
extern crate margen_platform;

pub mod probe;

/// The crate's C functions, generated from `include/margen/skia.h` (see `margen_build::Ffi`): the two probes
/// [`probe`] wraps.
#[doc(hidden)]
#[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code)]
pub mod sys {
    include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
}
