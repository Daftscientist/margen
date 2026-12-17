//! WebKit's font layer, below the CSS parser: font descriptions, choosing a face within a family, the generic
//! families an application configures per script, which script a locale uses, font-size-adjust, font feature
//! settings and the character classes of CSS text spacing. It also holds the text run and glyph buffer types that
//! shaping fills.
//!
//! Every answer comes from WebCore's own C++, so it is exactly the engine's. So far the crate is the font *value*
//! layer: it opens no font file and shapes no text. The font backend (loading fonts through fontconfig, glyph
//! lookup and shaping with HarfBuzz through Skia, the font cascade) joins it once the Skia crate exists; see the
//! crate's README.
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

// The native code needs WTF, the graphics value types and the generic family names; make sure their static
// libraries are part of the link.
extern crate gfxtypes;
extern crate margen_wtf;
extern crate webnames;

mod description;
mod engine;
mod families;
mod matching;
mod script;
mod text;

pub use description::{family_name_hash, family_names_equal, Family, FontDescription};
pub use families::{GenericFamilies, GenericFamily};
pub use matching::{bolder_weight, lighter_weight, select_face, FaceCapabilities, FontRequest, BOLD_WEIGHT, ITALIC_SLOPE, NORMAL_WEIGHT, NORMAL_WIDTH};
pub use script::{script_for_locale, Script};
pub use text::{feature_settings, feature_settings_equal, size_adjust_aspect, size_adjusted, spacing_class, SizeAdjustMetric, SizeMetrics, SpacingClass};
