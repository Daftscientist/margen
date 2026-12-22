//! WebKit's font backend on Skia: the implementation of fontcore's font backend interface (`FontBackend.h`) that
//! finds fonts in a font set, loads them as Skia typefaces, measures their glyphs with Skia, shapes complex text with
//! HarfBuzz and loads web fonts. A host installs it once with [`install`]; until then fontcore's fonts are empty faces.
//!
//! Fonts are deterministic. The default font set is the bundled fonts of [`margen_fonts`] (Noto, Poppins and the Ahem
//! reference face): no installed font changes how a page measures or shapes, and fontconfig is not used at all. The
//! default font and `serif` are Noto Serif with the ascent and descent of Times, as web pages expect. A
//! program that wants other fonts assembles a [`FontList`] (bytes, files of the host's catalogue, or the host's
//! installed fonts with `add_system`), opens it as a [`FontSet`] and runs its text jobs with [`FontSet::run`].
//!
//! The font classes themselves (fonts, font cascades with their fallback, the font cache, the two shapers) are
//! fontcore's, and the font values are fontvalues'; both are re-exported here, so that a program that uses fonts
//! needs one crate. The crate measures and shapes text; it draws nothing itself (text is drawn through `paintlist`'s
//! graphics context, and the pixels come from a paint backend such as `pixpaint`, which draws this backend's fonts
//! with Skia).
//!
//! ```
//! use textshape::{select_face, FaceCapabilities, FontRequest};
//! textshape::install();
//! let faces = [
//!     FaceCapabilities::fixed(400.0, 100.0, 0.0),
//!     FaceCapabilities::fixed(700.0, 100.0, 0.0),
//! ];
//! let bold = FontRequest { weight: 600.0, ..FontRequest::default() };
//! assert_eq!(select_face(bold, &faces), Some(1));
//! ```

#![no_std]

extern crate alloc;

// The native code needs WTF, the font classes (fontcore), the font values, the generic family names, SharedBuffer
// (resload), the font list (margen-fonts) and Skia's fonts; naming the crates makes their static libraries, and the
// system libraries Skia links, part of the link.
extern crate fontcore;
extern crate fontvalues;
extern crate gfxtypes;
extern crate margen_fonts;
extern crate margen_skia;
extern crate margen_wtf;
extern crate resload;
extern crate webnames;

mod font_set;

/// The crate's C functions, generated from `include/margen/textshape.h` (see `margen_build::Ffi`).
#[doc(hidden)]
#[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code)]
pub mod sys {
    include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
}

/// Installs the Skia font backend for the process: from then on fonts are those of the font set, the bundled fonts
/// unless a program selects another with [`FontSet::run`]. Call it before the first font is made; calling it again
/// does nothing.
pub fn install() {
    // SAFETY: installing has no preconditions; the native side installs once.
    unsafe { sys::margen_textshape_install() }
}

pub use font_set::{FontCascadeExt, FontSet};
pub use fontcore::{installed_family, FontCascade, FontInfo, GlyphInfo, ShapedGlyph, ShapedRun, Shaper};
// The font values, from the crate that holds them.
pub use fontvalues::{
    bolder_weight, family_name_hash, family_names_equal, feature_settings, feature_settings_equal, lighter_weight, script_for_locale, select_face, size_adjust_aspect,
    size_adjusted, spacing_class, FaceCapabilities, Family, FontDescription, FontRequest, GenericFamilies, GenericFamily, Script, SizeAdjustMetric, SizeMetrics, SpacingClass,
    BOLD_WEIGHT, ITALIC_SLOPE, NORMAL_WEIGHT, NORMAL_WIDTH,
};
pub use margen_fonts::FontList;
