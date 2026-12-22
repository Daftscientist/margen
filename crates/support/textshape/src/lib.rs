//! WebKit's font layer, below the CSS parser. It holds the font values (font descriptions, choosing a face within a
//! family, the generic families an application configures per script, which script a locale uses,
//! font-size-adjust, font feature settings, the character classes of CSS text spacing, the text run and glyph
//! buffer types) and the font backend that turns them into fonts: a cascade over an ordered list of fonts,
//! glyph lookup and the simple and HarfBuzz shapers. Drawing goes through paintlist.
//! The default list contains only bundled fonts. Use [`FontList`] to assemble sources
//! and [`FontSet::run`] to select them for a job.
//!
//! ```
//! use textshape::{select_face, FaceCapabilities, FontRequest};
//! let faces = [
//!     FaceCapabilities::fixed(400.0, 100.0, 0.0),
//!     FaceCapabilities::fixed(700.0, 100.0, 0.0),
//! ];
//! let bold = FontRequest { weight: 600.0, ..FontRequest::default() };
//! assert_eq!(select_face(bold, &faces), Some(1));
//! ```

#![no_std]

extern crate alloc;

// The native code needs WTF, the graphics value types, the generic family names, SharedBuffer (resload) and Skia's
// fonts; naming the crates makes their static libraries, and the system libraries Skia links, part of the link.
extern crate gfxtypes;
extern crate margen_skia;
extern crate margen_wtf;
extern crate paintlist;
extern crate resload;
extern crate webnames;

mod description;
mod engine;
mod families;
mod font_set;
mod fonts;
mod matching;
mod script;
mod text;

/// The crate's C functions, generated from `include/margen/textshape.h` and `src/font_set.h` (see `margen_build::Ffi`). The safe API is
/// built on them; they are public for the crates above, whose generated declarations name the types they share.
#[doc(hidden)]
#[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code)]
pub mod sys {
    include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
}

pub use description::{family_name_hash, family_names_equal, Family, FontDescription};
pub use families::{GenericFamilies, GenericFamily};
pub use font_set::FontSet;
pub use margen_fonts::FontList;
pub use fonts::{installed_family, FontCascade, FontInfo, GlyphInfo, ShapedGlyph, ShapedRun, Shaper};
pub use matching::{bolder_weight, lighter_weight, select_face, FaceCapabilities, FontRequest, BOLD_WEIGHT, ITALIC_SLOPE, NORMAL_WEIGHT, NORMAL_WIDTH};
pub use script::{script_for_locale, Script};
pub use text::{feature_settings, feature_settings_equal, size_adjust_aspect, size_adjusted, spacing_class, SizeAdjustMetric, SizeMetrics, SpacingClass};
