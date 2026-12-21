//! The fonts installed on the system, for font matching and fallback.
//!
//! The engine does not read font directories or ask a font service itself: the host lists the faces it has and
//! hands over a face's bytes when the engine wants them. Matching a CSS font family to a face is the engine's
//! work, from these descriptions.

use alloc::string::String;
use alloc::sync::Arc;
use alloc::vec::Vec;

use crate::host;

/// Upright, italic or oblique.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
#[repr(u8)]
pub enum FontStyle {
    /// Upright.
    Normal = 0,
    /// Italic: a separate design.
    Italic = 1,
    /// Oblique: the upright design slanted.
    Oblique = 2,
}

/// One face of an installed font, as the host describes it.
#[derive(Clone, Debug, PartialEq, Eq, Hash)]
pub struct FontFace {
    /// The family name, as CSS `font-family` would name it ("DejaVu Sans").
    pub family: String,
    /// The weight, 1 to 1000 (400 regular, 700 bold).
    pub weight: u16,
    /// Upright, italic or oblique.
    pub style: FontStyle,
    /// The width, as a percentage of normal (50 to 200; 100 normal).
    pub stretch: u16,
    /// Which face of a collection file (a `.ttc`) this is; 0 for a file with one face.
    pub index: u32,
    /// Where the host finds the face: its own value, such as a file path, passed back to [`Fonts::load`]. The
    /// engine never interprets it.
    pub locator: String,
}

/// The bytes of a font file (OpenType, TrueType or a collection), shared and immutable.
#[derive(Clone)]
pub struct FontData(Arc<dyn AsRef<[u8]> + Send + Sync>);

impl FontData {
    /// Wraps the bytes: a `Vec<u8>`, a `&'static [u8]`, or a host's own type, such as a mapped file.
    pub fn new(bytes: impl AsRef<[u8]> + Send + Sync + 'static) -> Self {
        FontData(Arc::new(bytes))
    }

    /// The bytes.
    pub fn bytes(&self) -> &[u8] {
        (*self.0).as_ref()
    }
}

impl core::fmt::Debug for FontData {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        f.debug_struct("FontData").field("length", &self.bytes().len()).finish()
    }
}

/// The installed fonts (see [`Platform::fonts`](crate::Platform::fonts)).
pub trait Fonts: Sync {
    /// Every face the host offers, at the time of the call.
    fn faces(&self) -> Vec<FontFace>;

    /// The bytes of the file that holds `face` (one of those [`faces`](Self::faces) returned), or `None` if it
    /// cannot be read any more.
    fn load(&self, face: &FontFace) -> Option<FontData>;
}

/// Every installed face; empty when the host offers no fonts.
pub fn faces() -> Vec<FontFace> {
    host().fonts().map(|fonts| fonts.faces()).unwrap_or_default()
}

/// The bytes of an installed face.
pub fn load(face: &FontFace) -> Option<FontData> {
    host().fonts()?.load(face)
}
