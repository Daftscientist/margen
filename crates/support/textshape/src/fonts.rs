//! Fonts: a font description turned into installed fonts (WebKit's `FontCascade`, through its `FontCache` and
//! fontconfig), glyph lookup with fallback, and text measured and shaped by the engine's two shapers.
//!
//! Which fonts exist is fontconfig's answer: the system's fonts, or the ones a configuration named in
//! `FONTCONFIG_FILE` lists. The crate reads that configuration once, the first time a font is looked up.

use alloc::{borrow::ToOwned, string::String, vec::Vec};
use crate::description::FontDescription;
use crate::engine::{on_engine_thread, take_string, Native};
use core::ffi::c_char;
use crate::sys::*;

type RawFontInfo = margen_textshape_font_info;
type RawShapedGlyph = margen_textshape_shaped_glyph;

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
    /// `ComplexTextController`: HarfBuzz, for scripts that need reordering, ligatures or marks.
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

/// A font pointer carried out of an engine-thread job (raw pointers are not `Send`).
struct PaintFontPtr(*const paintlist::sys::margen_paintlist_font);
// SAFETY: the font is only used on the engine thread; paintlist::PaintFont makes its calls there.
unsafe impl Send for PaintFontPtr {}

fn paintlist_font(font: *const paintlist::sys::margen_paintlist_font) -> PaintFontPtr {
    PaintFontPtr(font)
}

/// A font description resolved to fonts: the families of its list that are installed, in order, then the fonts
/// fontconfig offers for characters none of them has. No web fonts take part.
///
/// ```no_run
/// use textshape::{Family, FontCascade, FontDescription};
/// let mut description = FontDescription::new();
/// description.set_families(&[Family::Named("DejaVu Sans".into())]);
/// description.set_size(16.0, 16.0);
/// let cascade = FontCascade::new(&description);
/// println!("{} is {}px wide", "Hello", cascade.width("Hello"));
/// ```
#[derive(Debug)]
pub struct FontCascade {
    native: Native<margen_textshape_cascade>,
}

fn string_result(f: impl FnOnce(&mut usize) -> *mut c_char) -> Option<String> {
    let mut len = 0;
    let ptr = f(&mut len);
    unsafe { take_string(ptr, len) }
}

impl FontCascade {
    /// The cascade for a copy of `description`; later changes to the description do not reach it.
    pub fn new(description: &FontDescription) -> Self {
        let description = description.native();
        Self { native: on_engine_thread(move || Native(unsafe { margen_textshape_cascade_new(description.ptr()) })) }
    }

    /// The primary font as a font to draw with: a graphics context (paintlist) draws glyphs of it, and a display list
    /// that records them keeps it alive.
    pub fn primary_paint_font(&self) -> paintlist::PaintFont {
        let native = self.native;
        let font = on_engine_thread(move || paintlist_font(unsafe { margen_textshape_cascade_primary_paint_font(native.ptr()) }));
        // SAFETY: the shim took a reference for us, which the PaintFont now owns.
        unsafe { paintlist::PaintFont::from_raw(font.0) }
    }

    /// The primary font: the first family of the list that is installed, else the font cache's last resort font.
    pub fn primary_font(&self) -> FontInfo {
        let native = self.native;
        on_engine_thread(move || {
            let mut info = RawFontInfo::default();
            let family = string_result(|len| unsafe { margen_textshape_cascade_primary_font(native.ptr(), &mut info, len) }).unwrap_or_default();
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
    /// fontconfig finds. `None` when no installed font has the character.
    pub fn glyph(&self, character: char) -> Option<GlyphInfo> {
        let native = self.native;
        on_engine_thread(move || {
            let mut glyph = 0;
            let family = string_result(|len| unsafe { margen_textshape_cascade_glyph(native.ptr(), character as u32, &mut glyph, len) })?;
            Some(GlyphInfo { glyph, family })
        })
    }

    /// The shaper the engine picks for `text`.
    pub fn shaper(&self, text: &str) -> Shaper {
        let native = self.native;
        let text = text.to_owned();
        match on_engine_thread(move || unsafe { margen_textshape_cascade_code_path(native.ptr(), text.as_ptr().cast(), text.len()) }) {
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
        on_engine_thread(move || unsafe { margen_textshape_cascade_width(native.ptr(), text.as_ptr().cast(), text.len(), rtl) })
    }

    /// Draws `text` into `context` as the engine paints a run of text (`FontCascade::drawText`): shaped by the shaper
    /// the engine picks, laid out right to left when `rtl` is true, its baseline starting at `origin`, in the
    /// context's fill colour. A recorder records the glyphs; a rasterising context (pixpaint's) draws them. Returns
    /// the run's width.
    pub fn draw_text(&self, context: &mut dyn paintlist::GraphicsContext, text: &str, rtl: bool, origin: gfxtypes::Point) -> f32 {
        let native = self.native;
        let context = context.native_context();
        let text = text.to_owned();
        // SAFETY: the cascade and the context are alive for the call.
        on_engine_thread(move || unsafe {
            margen_textshape_cascade_draw_text(native.ptr(), context.get(), text.as_ptr().cast(), text.len(), rtl, origin.x, origin.y)
        })
    }

    /// Shape `text` with the given shaper (the simple shaper for [`Shaper::SimpleWithGlyphOverflow`]), laid out
    /// right to left when `rtl` is true.
    pub fn shape(&self, text: &str, shaper: Shaper, rtl: bool) -> ShapedRun {
        let native = self.native;
        let text = text.to_owned();
        on_engine_thread(move || unsafe {
            let run = margen_textshape_cascade_shape(native.ptr(), text.as_ptr().cast(), text.len(), rtl, shaper == Shaper::Complex);
            let count = margen_textshape_shaped_run_count(run);
            let mut glyphs = Vec::with_capacity(count);
            for index in 0..count {
                let mut raw = RawShapedGlyph::default();
                let family = string_result(|len| margen_textshape_shaped_run_glyph(run, index, &mut raw, len)).unwrap_or_default();
                glyphs.push(ShapedGlyph { glyph: raw.glyph, advance: raw.advance, offset: usize::try_from(raw.offset).ok(), family });
            }
            let width = margen_textshape_shaped_run_width(run);
            margen_textshape_shaped_run_free(run);
            ShapedRun { glyphs, width }
        })
    }
}

impl Drop for FontCascade {
    fn drop(&mut self) {
        let native = self.native;
        on_engine_thread(move || unsafe { margen_textshape_cascade_free(native.ptr()) });
    }
}

/// The family name of the installed font the font cache finds for `family`, spelled as the font spells it, or
/// `None` when no installed font belongs to the family. Family names match case-insensitively.
pub fn installed_family(family: &str) -> Option<String> {
    let family = family.to_owned();
    on_engine_thread(move || string_result(|len| unsafe { margen_textshape_installed_family(family.as_ptr().cast(), family.len(), len) }))
}
