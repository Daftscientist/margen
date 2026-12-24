//! Choosing a face from a family: CSS Fonts 4 font matching (section 5.2) over weight, width and slope, and the
//! relative weights `bolder` and `lighter`.

use alloc::vec::Vec;
use crate::engine::on_engine_thread;
use crate::sys::*;

/// The normal weight (400), width (100%) and the slope WebKit uses for `italic` (14 degrees).
pub const NORMAL_WEIGHT: f32 = 400.0;
pub const BOLD_WEIGHT: f32 = 700.0;
pub const NORMAL_WIDTH: f32 = 100.0;
pub const ITALIC_SLOPE: f32 = 14.0;

/// What a style asks for: CSS `font-weight`, `font-width` (a percentage) and, for italic or oblique text, the slope
/// in degrees (`None` for `font-style: normal`).
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct FontRequest {
    pub weight: f32,
    pub width: f32,
    pub slope: Option<f32>,
}

impl Default for FontRequest {
    fn default() -> Self {
        Self { weight: NORMAL_WEIGHT, width: NORMAL_WIDTH, slope: None }
    }
}

/// What one face of a family offers on each axis, as closed ranges. A static face has a single value per axis
/// (minimum equal to maximum); a variable font covers a range.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct FaceCapabilities {
    pub weight: (f32, f32),
    pub width: (f32, f32),
    pub slope: (f32, f32),
}

impl FaceCapabilities {
    /// A static face: one weight, one width, one slope (0 for upright).
    pub fn fixed(weight: f32, width: f32, slope: f32) -> Self {
        Self { weight: (weight, weight), width: (width, width), slope: (slope, slope) }
    }
}

pub(crate) type RawRequest = margen_fontvalues_font_request;

impl From<FontRequest> for RawRequest {
    fn from(request: FontRequest) -> Self {
        Self { weight: request.weight, width: request.width, has_slope: request.slope.is_some(), slope: request.slope.unwrap_or(0.0) }
    }
}

type RawCapabilities = margen_fontvalues_face_capabilities;

/// The index in `faces` of the face the engine picks for `request`, or `None` when there is no face. Width is
/// matched first, then style, then weight, each narrowing the candidates as CSS Fonts 4 section 5.2 describes.
pub fn select_face(request: FontRequest, faces: &[FaceCapabilities]) -> Option<usize> {
    if faces.is_empty() {
        return None;
    }
    let raw: Vec<RawCapabilities> = faces
        .iter()
        .map(|f| RawCapabilities {
            weight_min: f.weight.0.min(f.weight.1),
            weight_max: f.weight.0.max(f.weight.1),
            width_min: f.width.0.min(f.width.1),
            width_max: f.width.0.max(f.width.1),
            slope_min: f.slope.0.min(f.slope.1),
            slope_max: f.slope.0.max(f.slope.1),
        })
        .collect();
    let request = RawRequest::from(request);
    Some(on_engine_thread(move || unsafe { margen_fontvalues_select_face(&request, raw.as_ptr(), raw.len()) }))
}

/// Whether the engine slants a face itself for `requested` degrees of slope (positive leans right), because the face, with
/// slopes in the closed range `face`, is less slanted than the request and than italic text ([`ITALIC_SLOPE`]).
pub fn needs_synthetic_oblique(requested: f32, face: (f32, f32)) -> bool {
    on_engine_thread(move || unsafe { margen_fontvalues_needs_synthetic_oblique(requested, face.0, face.1) })
}

/// The weight `font-weight: bolder` gives over an inherited `weight` (CSS Fonts 4, section 2.2).
pub fn bolder_weight(weight: f32) -> f32 {
    on_engine_thread(move || unsafe { margen_fontvalues_bolder_weight(weight) })
}

/// The weight `font-weight: lighter` gives under an inherited `weight` (CSS Fonts 4, section 2.2).
pub fn lighter_weight(weight: f32) -> f32 {
    on_engine_thread(move || unsafe { margen_fontvalues_lighter_weight(weight) })
}
