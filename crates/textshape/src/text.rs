//! Text values the font layer computes with: font-size-adjust, font-feature-settings and the character classes of
//! CSS text spacing.

use crate::engine::on_engine_thread;

/// The font metric `font-size-adjust` keeps in proportion.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum SizeAdjustMetric {
    ExHeight = 0,
    CapHeight = 1,
    ChWidth = 2,
    IcWidth = 3,
    IcHeight = 4,
}

/// The metrics of a font that `font-size-adjust` can use, in pixels at the font's size; `None` when the font does not
/// have the metric.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct SizeMetrics {
    pub x_height: Option<f32>,
    pub cap_height: Option<f32>,
    /// The advance of `0`.
    pub zero_width: Option<f32>,
    /// The advance of the CJK water ideograph (U+6C34).
    pub ideogram_width: Option<f32>,
}

#[repr(C)]
struct RawMetrics {
    x_height: f32,
    cap_height: f32,
    zero_width: f32,
    ideogram_width: f32,
}

/// The class of a character for CSS `text-autospace` and `text-spacing-trim` (css-text-4), as bits.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum SpacingClass {
    Undefined = 0,
    Ideograph = 1 << 0,
    NonIdeographLetter = 1 << 1,
    NonIdeographNumeral = 1 << 2,
    FullWidthOpeningPunctuation = 1 << 3,
    FullWidthClosingPunctuation = 1 << 4,
    FullWidthMiddleDotPunctuation = 1 << 5,
    FullWidthColonPunctuation = 1 << 6,
    FullWidthDotPunctuation = 1 << 7,
}

extern "C" {
    fn margen_textshape_font_size_adjust_aspect(metric: u8, computed_size: f32, metrics: *const RawMetrics) -> f32;
    fn margen_textshape_font_size_adjust_size(metric: u8, aspect: f32, size: f32, metrics: *const RawMetrics) -> f32;
    fn margen_textshape_spacing_class(character: u32) -> u8;
    fn margen_textshape_feature_settings(tags: *const [u8; 4], values: *const i32, count: usize, out_tags: *mut [u8; 4], out_values: *mut i32) -> usize;
    fn margen_textshape_feature_settings_equal(a_tags: *const [u8; 4], a_values: *const i32, a_count: usize, b_tags: *const [u8; 4], b_values: *const i32, b_count: usize) -> bool;
}

/// The aspect value `font-size-adjust: <metric> from-font` takes from a font of `size` pixels with `metrics`: the
/// metric divided by the size. `None` when the font lacks the metric or the size is zero.
pub fn size_adjust_aspect(metric: SizeAdjustMetric, size: f32, metrics: SizeMetrics) -> Option<f32> {
    let raw = RawMetrics::from(metrics);
    let aspect = on_engine_thread(move || unsafe { margen_textshape_font_size_adjust_aspect(metric as u8, size, &raw) });
    (!aspect.is_nan()).then_some(aspect)
}

/// The size, in pixels, that `font-size-adjust: <metric> <aspect>` gives a font of `size` pixels with `metrics`: the
/// size at which the metric is `aspect` times the size. A font without the metric keeps its size. The engine then
/// caps the result at its largest font size.
///
/// # Panics
///
/// When `aspect` is not positive (`font-size-adjust: 0` and `none` never reach this computation).
pub fn size_adjusted(metric: SizeAdjustMetric, aspect: f32, size: f32, metrics: SizeMetrics) -> f32 {
    assert!(aspect > 0.0, "font-size-adjust aspect must be positive, got {aspect}");
    let raw = RawMetrics::from(metrics);
    on_engine_thread(move || unsafe { margen_textshape_font_size_adjust_size(metric as u8, aspect, size, &raw) })
}

impl From<SizeMetrics> for RawMetrics {
    fn from(metrics: SizeMetrics) -> Self {
        Self {
            x_height: metrics.x_height.unwrap_or(f32::NAN),
            cap_height: metrics.cap_height.unwrap_or(f32::NAN),
            zero_width: metrics.zero_width.unwrap_or(f32::NAN),
            ideogram_width: metrics.ideogram_width.unwrap_or(f32::NAN),
        }
    }
}

/// The text-spacing class of `c`.
pub fn spacing_class(c: char) -> SpacingClass {
    let bits = on_engine_thread(move || unsafe { margen_textshape_spacing_class(c as u32) });
    match bits {
        0x01 => SpacingClass::Ideograph,
        0x02 => SpacingClass::NonIdeographLetter,
        0x04 => SpacingClass::NonIdeographNumeral,
        0x08 => SpacingClass::FullWidthOpeningPunctuation,
        0x10 => SpacingClass::FullWidthClosingPunctuation,
        0x20 => SpacingClass::FullWidthMiddleDotPunctuation,
        0x40 => SpacingClass::FullWidthColonPunctuation,
        0x80 => SpacingClass::FullWidthDotPunctuation,
        _ => SpacingClass::Undefined,
    }
}

/// A `font-feature-settings` list as the engine keeps it, built from settings in source order: a later setting of a
/// tag replaces an earlier one, and the list is sorted by tag.
pub fn feature_settings(settings: &[([u8; 4], i32)]) -> Vec<([u8; 4], i32)> {
    let tags: Vec<[u8; 4]> = settings.iter().map(|s| s.0).collect();
    let values: Vec<i32> = settings.iter().map(|s| s.1).collect();
    on_engine_thread(move || {
        let mut out_tags = vec![[0u8; 4]; tags.len()];
        let mut out_values = vec![0i32; tags.len()];
        let n = unsafe { margen_textshape_feature_settings(tags.as_ptr(), values.as_ptr(), tags.len(), out_tags.as_mut_ptr(), out_values.as_mut_ptr()) };
        out_tags.into_iter().zip(out_values).take(n).collect()
    })
}

/// Whether two lists of settings make equal `font-feature-settings`, as font descriptions compare them.
pub fn feature_settings_equal(a: &[([u8; 4], i32)], b: &[([u8; 4], i32)]) -> bool {
    let (a_tags, a_values): (Vec<[u8; 4]>, Vec<i32>) = a.iter().copied().unzip();
    let (b_tags, b_values): (Vec<[u8; 4]>, Vec<i32>) = b.iter().copied().unzip();
    on_engine_thread(move || unsafe {
        margen_textshape_feature_settings_equal(a_tags.as_ptr(), a_values.as_ptr(), a_tags.len(), b_tags.as_ptr(), b_values.as_ptr(), b_tags.len())
    })
}
