//! End-to-end checks of the built Skia: draw into a raster surface and read the pixels back, and match a font through
//! fontconfig and measure one of its glyphs. Each call goes through Skia's real code (`shim/probe.cpp`).

use alloc::{string::String, vec, vec::Vec};
use alloc::ffi::CString;
use core::ffi::CStr;

use crate::sys::*;

/// A colour as red, green, blue and alpha, 8 bits each, not premultiplied.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Rgba(pub u8, pub u8, pub u8, pub u8);

impl Rgba {
    /// Skia's packed form, 0xAARRGGBB.
    fn to_argb(self) -> u32 {
        u32::from_be_bytes([self.3, self.0, self.1, self.2])
    }
}

/// A rectangle by its edges, in pixels.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Rect {
    pub left: f32,
    pub top: f32,
    pub right: f32,
    pub bottom: f32,
}

/// A width x height image, row after row.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Pixels {
    pub width: usize,
    pub height: usize,
    pub data: Vec<Rgba>,
}

impl Pixels {
    /// The pixel at column `x` of row `y`.
    pub fn at(&self, x: usize, y: usize) -> Rgba {
        self.data[y * self.width + x]
    }
}

/// Fills a `width` x `height` raster surface with `background`, draws `rect` filled with `color` (no anti-aliasing,
/// so the rectangle covers exactly the pixels whose centres it contains), and returns the surface's pixels. None if
/// Skia cannot make a surface of that size.
///
/// ```
/// use margen_skia::probe::{fill_rect, Rect, Rgba};
///
/// let white = Rgba(255, 255, 255, 255);
/// let red = Rgba(255, 0, 0, 255);
/// let pixels = fill_rect(4, 4, white, Rect { left: 1.0, top: 1.0, right: 3.0, bottom: 3.0 }, red).unwrap();
/// assert_eq!(pixels.at(1, 1), red);
/// assert_eq!(pixels.at(0, 0), white);
/// ```
pub fn fill_rect(width: usize, height: usize, background: Rgba, rect: Rect, color: Rgba) -> Option<Pixels> {
    let (w, h) = (i32::try_from(width).ok()?, i32::try_from(height).ok()?);
    let mut bytes = vec![0u8; width.checked_mul(height)?.checked_mul(4)?];
    // SAFETY: `bytes` holds width * height * 4 bytes, what the shim writes for a surface of that size.
    let ok = unsafe {
        margen_skia_probe_fill_rect(w, h, background.to_argb(), rect.left, rect.top, rect.right, rect.bottom, color.to_argb(), bytes.as_mut_ptr())
    };
    ok.then(|| Pixels { width, height, data: bytes.chunks_exact(4).map(|p| Rgba(p[0], p[1], p[2], p[3])).collect() })
}

/// One glyph of a matched font, measured at a given size. Lengths are in pixels; y grows downwards, with the baseline
/// at 0.
#[derive(Clone, Debug, PartialEq)]
pub struct GlyphMeasure {
    /// The family name of the font fontconfig matched.
    pub family: String,
    /// The glyph's index in that font.
    pub glyph: u16,
    /// How far the pen moves after the glyph.
    pub advance: f32,
    /// The glyph's ink bounds, relative to its origin.
    pub bounds: Rect,
    /// The font's ascent (negative: above the baseline) and descent (positive) at that size.
    pub ascent: f32,
    pub descent: f32,
}

/// Matches `family` (normal weight, width and slant) through fontconfig with the font manager the engine uses
/// (Skia's fontconfig manager with the FreeType scanner), and measures the glyph for `character` at `size` pixels.
/// None when no installed font has that family, or the matched font has no glyph for `character`.
///
/// Fontconfig's configuration is loaded on each call, so a `FONTCONFIG_FILE` set beforehand decides which fonts are
/// installed.
pub fn measure_glyph(family: &str, size: f32, character: char) -> Option<GlyphMeasure> {
    let family = CString::new(family).ok()?;
    let mut out = margen_skia_glyph_measure::default();
    // SAFETY: `family` is NUL-terminated and `out` is a valid, writable struct of the layout the shim declares.
    let ok = unsafe { margen_skia_probe_measure_glyph(family.as_ptr(), size, character as u32, &mut out) };
    if !ok {
        return None;
    }
    // SAFETY: the shim leaves `family` NUL-terminated (it copies at most 127 bytes into a zeroed 128-byte array).
    let name = unsafe { CStr::from_ptr(out.family.as_ptr()) }.to_string_lossy().into_owned();
    Some(GlyphMeasure {
        family: name,
        glyph: out.glyph,
        advance: out.advance,
        bounds: Rect { left: out.left, top: out.top, right: out.right, bottom: out.bottom },
        ascent: out.ascent,
        descent: out.descent,
    })
}


