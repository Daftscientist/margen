//! WebKit's fonts with no font backend: fonts and font cascades with their fallback, the font cache, glyph pages,
//! text runs, bidi, and the two shapers that measure text (one glyph per character for simple text, the backend's
//! shaper for complex scripts). Everything that reads a font file (finding installed fonts, glyph metrics, glyph
//! lookup, shaping a run) is behind one interface, `FontBackend.h`, that a font backend implements and the host
//! installs: `textshape` is the backend on Skia and HarfBuzz, over the font set. Layout and style use the font classes here
//! and never see the backend.
//!
//! With no backend installed, every font is an empty face: zero metrics, no glyphs, and zero-width text. The font
//! values (descriptions, face selection, generic families and the rest) are the `fontvalues` crate's; they are
//! re-exported here so that a program that uses fonts needs one crate. Every answer comes from WebCore's own C++.
//!
//! ```
//! use fontcore::{Family, FontCascade, FontDescription};
//! let mut description = FontDescription::new();
//! description.set_families(&[Family::Named("DejaVu Sans".into())]);
//! description.set_size(16.0, 16.0);
//! // No font backend is installed in this example, so there are no fonts and the text has no width.
//! assert_eq!(FontCascade::new(&description).width("Hello"), 0.0);
//! ```

#![no_std]

extern crate alloc;

// The native code needs WTF, the graphics value types, the font values, the generic family names and SharedBuffer
// (resload); naming the crates makes their static libraries part of the link.
extern crate fontvalues;
extern crate gfxtypes;
extern crate margen_wtf;
extern crate resload;
extern crate webnames;

mod engine;
mod fonts;
mod selection;

/// The crate's C functions, generated from `include/margen/fontcore.h` (see `margen_build::Ffi`). The safe API is
/// built on them; they are public for the crates above, whose generated declarations name the types they share.
#[doc(hidden)]
#[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code)]
pub mod sys {
    include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
}

pub use selection::FontSelection;
pub use fonts::{installed_family, FontCascade, FontInfo, GlyphInfo, ShapedGlyph, ShapedRun, Shaper};
// The font values, from the crate that holds them.
pub use fontvalues::{
    bolder_weight, family_name_hash, family_names_equal, feature_settings, feature_settings_equal, lighter_weight, script_for_locale, select_face, size_adjust_aspect,
    size_adjusted, spacing_class, FaceCapabilities, Family, FontDescription, FontRequest, GenericFamilies, GenericFamily, Script, SizeAdjustMetric, SizeMetrics, SpacingClass,
    BOLD_WEIGHT, ITALIC_SLOPE, NORMAL_WEIGHT, NORMAL_WIDTH,
};
