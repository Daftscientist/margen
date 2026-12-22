//! Colours: WebCore's `Color`, its colour spaces, conversion between them, serialization, luminance, compositing
//! and interpolation.

use alloc::string::String;
use crate::ffi;

/// A colour space a [`Color`] can be expressed in (WebCore's `ColorSpace`, the spaces of CSS Color 4 plus the
/// extended-range variants the engine uses internally). The numbering is the engine's.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
#[repr(u8)]
pub enum ColorSpace {
    A98Rgb = 0,
    DisplayP3 = 1,
    ExtendedA98Rgb = 2,
    ExtendedDisplayP3 = 3,
    ExtendedLinearDisplayP3 = 4,
    ExtendedLinearSrgb = 5,
    ExtendedProPhotoRgb = 6,
    ExtendedRec2020 = 7,
    ExtendedSrgb = 8,
    Hsl = 9,
    Hwb = 10,
    Lch = 11,
    Lab = 12,
    LinearDisplayP3 = 13,
    LinearSrgb = 14,
    Oklch = 15,
    Oklab = 16,
    ProPhotoRgb = 17,
    Rec2020 = 18,
    Srgb = 19,
    XyzD50 = 20,
    XyzD65 = 21,
}

impl ColorSpace {
    /// Every colour space, in the engine's order.
    pub const ALL: [ColorSpace; 22] = [
        ColorSpace::A98Rgb,
        ColorSpace::DisplayP3,
        ColorSpace::ExtendedA98Rgb,
        ColorSpace::ExtendedDisplayP3,
        ColorSpace::ExtendedLinearDisplayP3,
        ColorSpace::ExtendedLinearSrgb,
        ColorSpace::ExtendedProPhotoRgb,
        ColorSpace::ExtendedRec2020,
        ColorSpace::ExtendedSrgb,
        ColorSpace::Hsl,
        ColorSpace::Hwb,
        ColorSpace::Lch,
        ColorSpace::Lab,
        ColorSpace::LinearDisplayP3,
        ColorSpace::LinearSrgb,
        ColorSpace::Oklch,
        ColorSpace::Oklab,
        ColorSpace::ProPhotoRgb,
        ColorSpace::Rec2020,
        ColorSpace::Srgb,
        ColorSpace::XyzD50,
        ColorSpace::XyzD65,
    ];

    fn from_raw(raw: u8) -> ColorSpace {
        ColorSpace::ALL[raw as usize]
    }

    /// The name the engine serializes the space with (`srgb`, `display-p3`, `oklab`, ...).
    pub fn name(self) -> String {
        // SAFETY: a valid colour space in, string out.
        ffi::string_from(|len| unsafe { ffi::margen_gfx_color_space_name(self as u8, len) }).unwrap_or_default()
    }
}

/// A colour.
///
/// [`Color::rgba`] makes the engine's common case, an 8-bit sRGB colour (CSS `#rrggbb`, `rgb()`, named colours);
/// [`Color::new`] makes a colour with float components in any [`ColorSpace`] (CSS `color()`, `lab()`, `oklch()`, ...).
/// Components are in the space's own order and units, with alpha (0 to 1) last.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Color {
    /// 8-bit sRGB with 8-bit alpha.
    Rgba(u8, u8, u8, u8),
    /// Float components in a colour space, alpha last.
    Components(ColorSpace, [f32; 4]),
}

/// How [`Color::interpolate`] mixes two colours: the space the mix happens in (always with premultiplied alpha, as
/// CSS `color-mix()` and gradients do).
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
#[repr(u8)]
pub enum Interpolation {
    Srgb = 0,
    LinearSrgb = 1,
    Oklab = 2,
    Lab = 3,
    XyzD65 = 4,
}

impl Color {
    pub const BLACK: Color = Color::Rgba(0, 0, 0, 255);
    pub const WHITE: Color = Color::Rgba(255, 255, 255, 255);
    pub const TRANSPARENT: Color = Color::Rgba(0, 0, 0, 0);

    pub const fn rgba(red: u8, green: u8, blue: u8, alpha: u8) -> Color {
        Color::Rgba(red, green, blue, alpha)
    }

    pub const fn new(space: ColorSpace, components: [f32; 4]) -> Color {
        Color::Components(space, components)
    }

    /// The CSS serialization (`rgb(255, 0, 0)`, `rgba(0, 0, 255, 0.5)`, `color(display-p3 1 0 0)`, `oklab(...)`).
    pub fn to_css(self) -> String {
        // SAFETY: plain value in, string out.
        ffi::string_from(|len| unsafe { ffi::margen_gfx_color_serialize_css(self.raw(), len) }).unwrap_or_default()
    }

    /// The HTML serialization (canvas `fillStyle`): `#rrggbb` for opaque sRGB colours.
    pub fn to_html(self) -> String {
        // SAFETY: plain value in, string out.
        ffi::string_from(|len| unsafe { ffi::margen_gfx_color_serialize_html(self.raw(), len) }).unwrap_or_default()
    }

    /// The engine's text form, as render tree dumps print it.
    pub fn dump(self) -> String {
        // SAFETY: plain value in, string out.
        ffi::string_from(|len| unsafe { ffi::margen_gfx_color_dump(self.raw(), len) }).unwrap_or_default()
    }

    /// The colour's components in another space (missing components resolved to zero), alpha last.
    pub fn to_space(self, space: ColorSpace) -> [f32; 4] {
        // SAFETY: plain values in and out.
        unsafe { ffi::margen_gfx_color_convert(self.raw(), space as u8) }.components
    }

    /// The same colour with a different alpha (0 to 1).
    pub fn with_alpha(self, alpha: f32) -> Color {
        // SAFETY: plain values in and out.
        Color::from_raw(unsafe { ffi::margen_gfx_color_with_alpha(self.raw(), alpha) })
    }

    /// Relative luminance (WCAG): 0 for black, 1 for white.
    pub fn luminance(self) -> f64 {
        // SAFETY: plain values in and out.
        unsafe { ffi::margen_gfx_color_luminance(self.raw()) }
    }

    /// WCAG contrast ratio between two colours: 1 to 21.
    pub fn contrast_ratio(self, other: Color) -> f64 {
        // SAFETY: plain values in and out.
        unsafe { ffi::margen_gfx_color_contrast_ratio(self.raw(), other.raw()) }
    }

    /// `self` painted over `backdrop` (Porter-Duff source-over).
    pub fn over(self, backdrop: Color) -> Color {
        // SAFETY: plain values in and out.
        Color::from_raw(unsafe { ffi::margen_gfx_color_blend_source_over(backdrop.raw(), self.raw()) })
    }

    /// The colour `progress` of the way (0 to 1) from `self` to `other`, mixed in `space`. The result is in the
    /// mixing space.
    pub fn interpolate(self, other: Color, space: Interpolation, progress: f64) -> Color {
        let mut out = ffi::Color::default();
        // SAFETY: plain values in; `out` is written on success, and every `Interpolation` is accepted.
        let ok = unsafe { ffi::margen_gfx_color_interpolate(self.raw(), other.raw(), space as u8, progress, &mut out) };
        assert!(ok, "the engine rejected interpolation method {space:?}");
        Color::from_raw(out)
    }

    pub(crate) fn raw(self) -> ffi::Color {
        match self {
            Color::Rgba(r, g, b, a) => ffi::Color {
                inline_bytes: true,
                space: ColorSpace::Srgb as u8,
                components: [r as f32, g as f32, b as f32, a as f32],
            },
            Color::Components(space, components) => ffi::Color { inline_bytes: false, space: space as u8, components },
        }
    }

    pub(crate) fn from_raw(raw: ffi::Color) -> Color {
        if raw.inline_bytes {
            let [r, g, b, a] = raw.components.map(|c| c as u8);
            Color::Rgba(r, g, b, a)
        } else {
            Color::Components(ColorSpace::from_raw(raw.space), raw.components)
        }
    }
}

/// Every [`ColorSpace`] number the engine knows; used to check the Rust numbering against the engine's.
pub fn color_space_is_known(raw: u8) -> bool {
    // SAFETY: plain values in and out.
    unsafe { ffi::margen_gfx_color_space_is_valid(raw) }
}

/// A canvas `globalCompositeOperation` value parsed by the engine: the Porter-Duff operator and the blend mode, as
/// the engine's numbers, with their names.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct CompositeOperation {
    pub operator: u8,
    pub blend_mode: u8,
    /// The engine's names for both, space-separated (`source-over normal`, `source-over multiply`).
    pub names: String,
}

/// Parses a canvas `globalCompositeOperation` value (`source-over`, `xor`, `multiply`, ...). `None` for a name the
/// engine does not accept.
pub fn parse_composite_operation(name: &str) -> Option<CompositeOperation> {
    let (mut operator, mut blend_mode) = (0u8, 0u8);
    // SAFETY: `name` is valid UTF-8 for its length; the shim writes both outputs on success.
    let ok = unsafe {
        ffi::margen_gfx_parse_composite_operator(name.as_ptr().cast(), name.len(), &mut operator, &mut blend_mode)
    };
    if !ok {
        return None;
    }
    // SAFETY: plain values in, string out.
    let names = ffi::string_from(|len| unsafe { ffi::margen_gfx_composite_operator_dump(operator, blend_mode, len) })
        .unwrap_or_default();
    Some(CompositeOperation { operator, blend_mode, names })
}
