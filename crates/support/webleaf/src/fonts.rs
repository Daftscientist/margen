//! Reading fonts with Fontations (`skrifa`): the character map, glyph advances, outlines and variations of TrueType,
//! OpenType (CFF and CFF2) and variable fonts, in font units.
//!
//! This reads font files and nothing else. Which fonts exist on the machine (system font discovery), turning
//! outlines into pixels and shaping belong to the host adapters and to other crates; no operating system library is
//! involved, so a font gives the same numbers everywhere.

use alloc::string::{String, ToString};
use alloc::vec::Vec;
use skrifa::instance::{LocationRef, Size};
use skrifa::outline::{DrawSettings, OutlinePen};
use skrifa::raw::{FileRef, TableProvider};
use skrifa::{FontRef, GlyphId, MetadataProvider};

/// A font opened from its bytes (one face of a collection when it is one).
#[derive(Clone)]
pub struct Font<'a>(FontRef<'a>);

/// Why a font could not be opened.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct FontError(pub String);

/// A variation axis of a variable font.
#[derive(Clone, Debug, PartialEq)]
pub struct Axis {
    /// The four-letter tag (`wght`, `wdth`, `opsz`, ...).
    pub tag: String,
    pub min: f32,
    pub default: f32,
    pub max: f32,
}

/// One step of an outline, in font units.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum PathCommand {
    MoveTo(f32, f32),
    LineTo(f32, f32),
    QuadTo(f32, f32, f32, f32),
    CurveTo(f32, f32, f32, f32, f32, f32),
    Close,
}

/// A position in the font's variation space: values per axis, in the axis units. Axes not named stay at their default.
#[derive(Clone, Debug, Default)]
pub struct Variation(skrifa::instance::Location);

impl<'a> Font<'a> {
    /// Open face `index` of the font file `data` (`0` for a file that is not a collection).
    pub fn new(data: &'a [u8], index: u32) -> Result<Font<'a>, FontError> {
        let file = FileRef::new(data).map_err(|e| FontError(alloc::format!("{e}")))?;
        let font = match file {
            FileRef::Font(font) if index == 0 => font,
            FileRef::Font(_) => return Err(FontError("a single font has only face 0".into())),
            FileRef::Collection(collection) => collection.get(index).map_err(|e| FontError(alloc::format!("{e}")))?,
        };
        Ok(Font(font))
    }

    /// How many faces `data` holds: more than 1 for a collection (`.ttc`).
    pub fn face_count(data: &[u8]) -> u32 {
        match FileRef::new(data) {
            Ok(FileRef::Collection(c)) => c.len(),
            Ok(FileRef::Font(_)) => 1,
            Err(_) => 0,
        }
    }

    pub fn units_per_em(&self) -> u16 {
        self.0.head().map(|h| h.units_per_em()).unwrap_or(0)
    }

    /// The horizontal header's ascender, descender and line gap, in font units.
    pub fn horizontal_metrics(&self) -> Option<(i16, i16, i16)> {
        let hhea = self.0.hhea().ok()?;
        Some((
            hhea.ascender().to_i16(),
            hhea.descender().to_i16(),
            hhea.line_gap().to_i16(),
        ))
    }

    pub fn glyph_count(&self) -> u32 {
        self.0.maxp().map(|m| m.num_glyphs() as u32).unwrap_or(0)
    }

    /// The glyph a character maps to (the font's best Unicode character map), if it has one.
    pub fn glyph_for_char(&self, c: char) -> Option<u32> {
        self.0.charmap().map(c as u32).map(|g| g.to_u32())
    }

    /// Every (character code, glyph) pair of the character map, in code point order.
    pub fn character_map(&self) -> Vec<(u32, u32)> {
        self.0.charmap().mappings().map(|(c, g)| (c, g.to_u32())).collect()
    }

    /// The variation axes; empty for a font that is not variable.
    pub fn axes(&self) -> Vec<Axis> {
        self.0
            .axes()
            .iter()
            .map(|a| Axis {
                tag: a.tag().to_string(),
                min: a.min_value(),
                default: a.default_value(),
                max: a.max_value(),
            })
            .collect()
    }

    /// A position in variation space from `(tag, value)` settings; values are clamped to the axis range.
    pub fn variation(&self, settings: &[(&str, f32)]) -> Variation {
        Variation(self.0.axes().location(settings.iter().copied()))
    }

    /// The horizontal advance of a glyph in font units, or `None` for a glyph the font does not have.
    pub fn advance(&self, glyph: u32, variation: &Variation) -> Option<f32> {
        if glyph >= self.glyph_count() {
            return None;
        }
        self.0
            .glyph_metrics(Size::unscaled(), &variation.0)
            .advance_width(GlyphId::new(glyph))
    }

    /// The glyph's outline, unhinted, in font units; empty for a glyph with no outline (a space).
    pub fn outline(&self, glyph: u32, variation: &Variation) -> Vec<PathCommand> {
        let mut path = Collect(Vec::new());
        if let Some(outline) = self.0.outline_glyphs().get(GlyphId::new(glyph)) {
            let _ = outline.draw(
                DrawSettings::unhinted(Size::unscaled(), LocationRef::from(&variation.0)),
                &mut path,
            );
        }
        path.0
    }
}

struct Collect(Vec<PathCommand>);

impl OutlinePen for Collect {
    fn move_to(&mut self, x: f32, y: f32) {
        self.0.push(PathCommand::MoveTo(x, y));
    }
    fn line_to(&mut self, x: f32, y: f32) {
        self.0.push(PathCommand::LineTo(x, y));
    }
    fn quad_to(&mut self, cx0: f32, cy0: f32, x: f32, y: f32) {
        self.0.push(PathCommand::QuadTo(cx0, cy0, x, y));
    }
    fn curve_to(&mut self, cx0: f32, cy0: f32, cx1: f32, cy1: f32, x: f32, y: f32) {
        self.0.push(PathCommand::CurveTo(cx0, cy0, cx1, cy1, x, y));
    }
    fn close(&mut self) {
        self.0.push(PathCommand::Close);
    }
}
