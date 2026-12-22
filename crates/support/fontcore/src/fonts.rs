//! Fonts: a font description turned into fonts (WebKit's `FontCascade`, through its `FontCache` and the installed
//! font backend), glyph lookup with fallback, and text measured and shaped by the engine's two shapers.
//!
//! Which fonts exist is the font backend's answer. With no backend installed there are none: every font is an empty
//! face, with zero metrics and no glyphs, and every text is zero pixels wide. `textshape::install()` installs the
//! Skia backend, whose fonts are the font set's: the bundled fonts by default.

use alloc::{borrow::ToOwned, string::String, vec::Vec};
use fontvalues::FontDescription;
use crate::engine::{on_engine_thread, take_string, Native};
use crate::selection::FontSelection;
use core::ffi::c_char;
use crate::sys::*;

type RawFontInfo = margen_fontcore_font_info;
type RawShapedGlyph = margen_fontcore_shaped_glyph;

/// A loaded font: its family as the font file names it, and its metrics in CSS pixels at the size it is used at.
#[derive(Clone, Debug, PartialEq)]
pub struct FontInfo {
    pub family: String,
    pub size: f32,
    pub ascent: f32,
    pub descent: f32,
    pub line_spacing: f32,
    /// The height of a lowercase x; 0 when the font does not say.
    pub x_height: f32,
    pub space_width: f32,
    pub units_per_em: u32,
}

/// A glyph of a font, and the family of the font it belongs to.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct GlyphInfo {
    pub glyph: u16,
    pub family: String,
}

/// Which of the engine's shapers measures a text (WebKit's `FontCascade::CodePath`).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Shaper {
    /// `WidthIterator`: one glyph per character, from the fonts' character maps.
    Simple,
    /// `ComplexTextController`: the font backend's shaper (HarfBuzz in the Skia backend), for scripts that need
    /// reordering, ligatures or marks.
    Complex,
    /// The simple shaper, with glyph bounds taken into account for overflow.
    SimpleWithGlyphOverflow,
}

/// One glyph of a shaped run.
#[derive(Clone, Debug, PartialEq)]
pub struct ShapedGlyph {
    pub glyph: u16,
    /// The horizontal advance, in CSS pixels.
    pub advance: f32,
    /// The UTF-16 offset in the text of the character the glyph starts at, when the shaper gives one.
    pub offset: Option<usize>,
    /// The family of the font the glyph is drawn with.
    pub family: String,
}

/// A run of text shaped into glyphs, in visual order (left to right).
#[derive(Clone, Debug, PartialEq)]
pub struct ShapedRun {
    pub glyphs: Vec<ShapedGlyph>,
    /// The width the shaper reports for the run, in CSS pixels.
    pub width: f32,
}

/// A font description resolved to fonts: the families of its list that the font backend has, in order, then the
/// fonts it offers for characters none of them has. No web fonts take part.
///
/// ```no_run
/// use fontcore::{Family, FontCascade, FontDescription};
/// let mut description = FontDescription::new();
/// description.set_families(&[Family::Named("DejaVu Sans".into())]);
/// description.set_size(16.0, 16.0);
/// let cascade = FontCascade::new(&description);
/// println!("{} is {}px wide", "Hello", cascade.width("Hello"));
/// ```
#[derive(Debug)]
pub struct FontCascade {
    native: Native<margen_fontcore_cascade>,
    fonts: FontSelection,
}

fn string_result(f: impl FnOnce(&mut usize) -> *mut c_char) -> Option<String> {
    let mut len = 0;
    let ptr = f(&mut len);
    unsafe { take_string(ptr, len) }
}

impl FontCascade {
    /// The cascade for a copy of `description`; later changes to the description do not reach it.
    pub fn new(description: &FontDescription) -> Self {
        let description = Native(description.native_description());
        on_engine_thread(move || Self {
            // The cascade finds fonts in the set that is active now, whenever it is used.
            fonts: FontSelection::current(),
            native: Native(unsafe { margen_fontcore_cascade_new(description.ptr()) }),
        })
    }

    /// Runs `job` on the engine thread with the font set this cascade was made under active, then restores the
    /// previous one, for crates whose C++ takes the native cascade ([`Self::native_cascade`]) and may look for fonts.
    #[doc(hidden)]
    pub fn in_fonts<T: Send>(&self, job: impl FnOnce() -> T + Send) -> T {
        self.fonts.run(job)
    }

    /// The native `WebCore::FontCascade`, for crates whose C++ takes one (paintlist draws text with it). Use it only
    /// on the engine thread, while the cascade is alive.
    #[doc(hidden)]
    pub fn native_cascade(&self) -> *const margen_fontcore_cascade {
        self.native.ptr()
    }

    /// The primary font: the first family of the list that is installed, else the font cache's last resort font.
    pub fn primary_font(&self) -> FontInfo {
        let native = self.native;
        self.fonts.run(move || {
            let mut info = RawFontInfo::default();
            let family = string_result(|len| unsafe { margen_fontcore_cascade_primary_font(native.ptr(), &mut info, len) }).unwrap_or_default();
            FontInfo {
                family,
                size: info.size,
                ascent: info.ascent,
                descent: info.descent,
                line_spacing: info.line_spacing,
                x_height: info.x_height,
                space_width: info.space_width,
                units_per_em: info.units_per_em,
            }
        })
    }

    /// The glyph `character` is drawn with: from the first font of the list that has it, else from a fallback font
    /// the font backend finds. `None` when no installed font has the character.
    pub fn glyph(&self, character: char) -> Option<GlyphInfo> {
        let native = self.native;
        self.fonts.run(move || {
            let mut glyph = 0;
            let family = string_result(|len| unsafe { margen_fontcore_cascade_glyph(native.ptr(), character as u32, &mut glyph, len) })?;
            Some(GlyphInfo { glyph, family })
        })
    }

    /// The shaper the engine picks for `text`.
    pub fn shaper(&self, text: &str) -> Shaper {
        let native = self.native;
        let text = text.to_owned();
        match self.fonts.run(move || unsafe { margen_fontcore_cascade_code_path(native.ptr(), text.as_ptr().cast(), text.len()) }) {
            0 => Shaper::Simple,
            1 => Shaper::Complex,
            _ => Shaper::SimpleWithGlyphOverflow,
        }
    }

    /// The width of `text` laid out left to right, as layout measures it, in CSS pixels.
    pub fn width(&self, text: &str) -> f32 {
        self.width_in_direction(text, false)
    }

    /// The width of `text`, laid out right to left when `rtl` is true.
    pub fn width_in_direction(&self, text: &str, rtl: bool) -> f32 {
        let native = self.native;
        let text = text.to_owned();
        self.fonts.run(move || unsafe { margen_fontcore_cascade_width(native.ptr(), text.as_ptr().cast(), text.len(), rtl) })
    }

    /// Shape `text` with the given shaper (the simple shaper for [`Shaper::SimpleWithGlyphOverflow`]), laid out
    /// right to left when `rtl` is true.
    pub fn shape(&self, text: &str, shaper: Shaper, rtl: bool) -> ShapedRun {
        let native = self.native;
        let text = text.to_owned();
        self.fonts.run(move || unsafe {
            let run = margen_fontcore_cascade_shape(native.ptr(), text.as_ptr().cast(), text.len(), rtl, shaper == Shaper::Complex);
            let count = margen_fontcore_shaped_run_count(run);
            let mut glyphs = Vec::with_capacity(count);
            for index in 0..count {
                let mut raw = RawShapedGlyph::default();
                let family = string_result(|len| margen_fontcore_shaped_run_glyph(run, index, &mut raw, len)).unwrap_or_default();
                glyphs.push(ShapedGlyph { glyph: raw.glyph, advance: raw.advance, offset: usize::try_from(raw.offset).ok(), family });
            }
            let width = margen_fontcore_shaped_run_width(run);
            margen_fontcore_shaped_run_free(run);
            ShapedRun { glyphs, width }
        })
    }
}

impl Drop for FontCascade {
    fn drop(&mut self) {
        let native = self.native;
        self.fonts.run(move || unsafe { margen_fontcore_cascade_free(native.ptr()) });
    }
}

/// The family name of the font the font cache finds for `family`, spelled as the font spells it, or `None` when the
/// font backend has no font of the family (always, with no backend installed). Family names match case-insensitively.
pub fn installed_family(family: &str) -> Option<String> {
    let family = family.to_owned();
    on_engine_thread(move || string_result(|len| unsafe { margen_fontcore_installed_family(family.as_ptr().cast(), family.len(), len) }))
}
