//! WebKit's font values: what CSS says about fonts, before any font is loaded. Font descriptions (family list, size,
//! weight, width, slope, locale and the many smaller settings), choosing a face within a family, the generic families
//! an application configures per script, which script a locale uses, `font-size-adjust`, font feature settings, the
//! text flags shaping reads and the character classes of CSS text spacing.
//!
//! The CSS parser produces these values and style computes with them; the fonts of `fontcore`, read by a font
//! backend (`textshape`), are made for them. This crate has no backend: no font files, no fontconfig, no Skia. Every
//! answer comes from WebCore's own C++, so it is exactly the engine's.
//!
//! ```
//! use fontvalues::{select_face, FaceCapabilities, FontRequest};
//! let faces = [
//!     FaceCapabilities::fixed(400.0, 100.0, 0.0),
//!     FaceCapabilities::fixed(700.0, 100.0, 0.0),
//! ];
//! let bold = FontRequest { weight: 600.0, ..FontRequest::default() };
//! assert_eq!(select_face(bold, &faces), Some(1));
//! ```

#![no_std]

extern crate alloc;

// The native code needs WTF, the graphics value types and the generic family names; naming the crates makes their
// static libraries part of the link.
extern crate gfxtypes;
extern crate margen_wtf;
extern crate webnames;

mod description;
mod engine;
mod families;
mod matching;
mod script;
mod text;

/// The crate's C functions, generated from `include/margen/fontvalues.h` (see `margen_build::Ffi`). The safe API is
/// built on them; they are public for the crates above, whose generated declarations name the types they share.
#[doc(hidden)]
#[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code)]
pub mod sys {
    include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
}

pub use description::{family_name_hash, family_names_equal, Family, FontDescription};
pub use families::{GenericFamilies, GenericFamily};
pub use matching::{bolder_weight, lighter_weight, needs_synthetic_oblique, select_face, FaceCapabilities, FontRequest, BOLD_WEIGHT, ITALIC_SLOPE, NORMAL_WEIGHT, NORMAL_WIDTH};
pub use script::{script_for_locale, Script};
pub use text::{feature_settings, feature_settings_equal, size_adjust_aspect, size_adjusted, spacing_class, SizeAdjustMetric, SizeMetrics, SpacingClass};
