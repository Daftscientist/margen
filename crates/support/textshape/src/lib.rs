//! WebKit's font backend on Skia: the font cache, which finds installed fonts through fontconfig and loads them as
//! Skia typefaces, the font cascade with its fallback, glyph lookup, and the two shapers that measure text, one glyph
//! per character for simple text and HarfBuzz for complex scripts.
//!
//! The font values it resolves (font descriptions, face selection, generic families, feature settings and the rest)
//! are the `fontvalues` crate's; they are re-exported here so that a program that uses fonts needs one crate. Every
//! answer comes from WebCore's own C++, so it is exactly the engine's. The crate measures and shapes text; it draws
//! nothing itself (text is drawn through `paintlist`'s graphics context, and the pixels come from a paint backend).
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

// The native code needs WTF, the graphics value types, the font values, the generic family names, SharedBuffer (resload)
// and Skia's fonts; naming the crates makes their static libraries, and the system libraries Skia links, part of the link.
extern crate fontvalues;
extern crate gfxtypes;
extern crate margen_skia;
extern crate margen_wtf;
extern crate paintlist;
extern crate resload;
extern crate webnames;

mod engine;
mod fonts;

/// The crate's C functions, generated from `include/margen/textshape.h` (see `margen_build::Ffi`). The safe API is
/// built on them; they are public for the crates above, whose generated declarations name the types they share.
#[doc(hidden)]
#[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code)]
pub mod sys {
    include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
}

pub use fonts::{installed_family, FontCascade, FontInfo, GlyphInfo, ShapedGlyph, ShapedRun, Shaper};
// The font values, from the crate that holds them.
pub use fontvalues::{
    bolder_weight, family_name_hash, family_names_equal, feature_settings, feature_settings_equal, lighter_weight, script_for_locale, select_face, size_adjust_aspect,
    size_adjusted, spacing_class, FaceCapabilities, Family, FontDescription, FontRequest, GenericFamilies, GenericFamily, Script, SizeAdjustMetric, SizeMetrics, SpacingClass,
    BOLD_WEIGHT, ITALIC_SLOPE, NORMAL_WEIGHT, NORMAL_WIDTH,
};
