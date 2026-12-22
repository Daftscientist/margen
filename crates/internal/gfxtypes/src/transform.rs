//! Transforms: WebCore's `AffineTransform` (2D), `TransformationMatrix` (3D, with perspective) and the CSS
//! transform functions (`TransformOperations`), composed and interpolated by the engine.

use alloc::{string::String, vec::Vec};
use crate::ffi;
use crate::geometry::{Point, Rect};

/// A 2D affine transform (WebCore's `AffineTransform`): `x' = a*x + c*y + e`, `y' = b*x + d*y + f`.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct AffineTransform {
    pub a: f64,
    pub b: f64,
    pub c: f64,
    pub d: f64,
    pub e: f64,
    pub f: f64,
}

impl Default for AffineTransform {
    fn default() -> AffineTransform {
        AffineTransform::IDENTITY
    }
}

impl AffineTransform {
    pub const IDENTITY: AffineTransform = AffineTransform { a: 1.0, b: 0.0, c: 0.0, d: 1.0, e: 0.0, f: 0.0 };

    pub const fn new(a: f64, b: f64, c: f64, d: f64, e: f64, f: f64) -> AffineTransform {
        AffineTransform { a, b, c, d, e, f }
    }

    /// The engine's `multiply`: the combined transform applies `other` first, then `self` (as the canvas
    /// `transform()` call and CSS transform lists compose).
    pub fn multiply(&self, other: &AffineTransform) -> AffineTransform {
        // SAFETY: plain values in and out.
        AffineTransform::from_raw(unsafe { ffi::margen_gfx_affine_multiply(self.raw(), other.raw()) })
    }

    /// The transform with a translation applied before it.
    pub fn translate(&self, x: f64, y: f64) -> AffineTransform {
        // SAFETY: plain values in and out.
        AffineTransform::from_raw(unsafe { ffi::margen_gfx_affine_translate(self.raw(), x, y) })
    }

    /// The transform with a scale applied before it.
    pub fn scale(&self, x: f64, y: f64) -> AffineTransform {
        // SAFETY: plain values in and out.
        AffineTransform::from_raw(unsafe { ffi::margen_gfx_affine_scale(self.raw(), x, y) })
    }

    /// The transform with a rotation by `degrees` (clockwise on screen) applied before it.
    pub fn rotate(&self, degrees: f64) -> AffineTransform {
        // SAFETY: plain values in and out.
        AffineTransform::from_raw(unsafe { ffi::margen_gfx_affine_rotate(self.raw(), degrees) })
    }

    /// The inverse; `None` when the transform collapses the plane (determinant zero).
    pub fn inverse(&self) -> Option<AffineTransform> {
        let mut out = ffi::Affine::default();
        // SAFETY: plain value in; `out` is written on success.
        unsafe { ffi::margen_gfx_affine_inverse(self.raw(), &mut out) }.then(|| AffineTransform::from_raw(out))
    }

    pub fn map_point(&self, point: Point) -> Point {
        // SAFETY: plain values in and out.
        Point::from_raw(unsafe { ffi::margen_gfx_affine_map_point(self.raw(), point.raw()) })
    }

    /// The bounding box of the transformed rectangle.
    pub fn map_rect(&self, rect: Rect) -> Rect {
        // SAFETY: plain values in and out.
        Rect::from_raw(unsafe { ffi::margen_gfx_affine_map_rect(self.raw(), rect.raw()) })
    }

    /// The engine's text form, as render tree dumps print it.
    pub fn dump(&self) -> String {
        // SAFETY: plain value in, string out.
        ffi::string_from(|len| unsafe { ffi::margen_gfx_affine_dump(self.raw(), len) }).unwrap_or_default()
    }

    pub(crate) fn raw(&self) -> ffi::Affine {
        ffi::Affine { values: [self.a, self.b, self.c, self.d, self.e, self.f] }
    }

    pub(crate) fn from_raw(raw: ffi::Affine) -> AffineTransform {
        let [a, b, c, d, e, f] = raw.values;
        AffineTransform { a, b, c, d, e, f }
    }
}

/// A 4x4 transform (WebCore's `TransformationMatrix`), for CSS 3D transforms and perspective. `m[row][column]`
/// uses the engine's notation: `m[0][0]` is m11, `m[3][0]` and `m[3][1]` are the x and y translation (points are row
/// vectors multiplied on the left).
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Matrix3D {
    pub m: [[f64; 4]; 4],
}

impl Default for Matrix3D {
    fn default() -> Matrix3D {
        Matrix3D::IDENTITY
    }
}

impl From<AffineTransform> for Matrix3D {
    fn from(t: AffineTransform) -> Matrix3D {
        Matrix3D { m: [[t.a, t.b, 0.0, 0.0], [t.c, t.d, 0.0, 0.0], [0.0, 0.0, 1.0, 0.0], [t.e, t.f, 0.0, 1.0]] }
    }
}

impl Matrix3D {
    pub const IDENTITY: Matrix3D =
        Matrix3D { m: [[1.0, 0.0, 0.0, 0.0], [0.0, 1.0, 0.0, 0.0], [0.0, 0.0, 1.0, 0.0], [0.0, 0.0, 0.0, 1.0]] };

    /// The engine's `multiply`: `other` is applied first, then `self`.
    pub fn multiply(&self, other: &Matrix3D) -> Matrix3D {
        // SAFETY: plain values in and out.
        Matrix3D::from_raw(unsafe { ffi::margen_gfx_matrix_multiply(self.raw(), other.raw()) })
    }

    pub fn translate3d(&self, x: f64, y: f64, z: f64) -> Matrix3D {
        // SAFETY: plain values in and out.
        Matrix3D::from_raw(unsafe { ffi::margen_gfx_matrix_translate3d(self.raw(), x, y, z) })
    }

    pub fn scale3d(&self, x: f64, y: f64, z: f64) -> Matrix3D {
        // SAFETY: plain values in and out.
        Matrix3D::from_raw(unsafe { ffi::margen_gfx_matrix_scale3d(self.raw(), x, y, z) })
    }

    /// Rotation by `degrees` about the axis `(x, y, z)`, like CSS `rotate3d()`.
    pub fn rotate3d(&self, x: f64, y: f64, z: f64, degrees: f64) -> Matrix3D {
        // SAFETY: plain values in and out.
        Matrix3D::from_raw(unsafe { ffi::margen_gfx_matrix_rotate3d(self.raw(), x, y, z, degrees) })
    }

    /// CSS `perspective(distance)`.
    pub fn perspective(&self, distance: f64) -> Matrix3D {
        // SAFETY: plain values in and out.
        Matrix3D::from_raw(unsafe { ffi::margen_gfx_matrix_apply_perspective(self.raw(), distance) })
    }

    pub fn inverse(&self) -> Option<Matrix3D> {
        let mut out = ffi::Matrix::default();
        // SAFETY: plain value in; `out` is written on success.
        unsafe { ffi::margen_gfx_matrix_inverse(self.raw(), &mut out) }.then(|| Matrix3D::from_raw(out))
    }

    /// Whether the matrix is a 2D affine transform (no z, no perspective).
    pub fn is_affine(&self) -> bool {
        // SAFETY: plain values in and out.
        unsafe { ffi::margen_gfx_matrix_is_affine(self.raw()) }
    }

    /// Maps a 3D point (with the perspective divide).
    pub fn map_point3d(&self, point: [f64; 3]) -> [f64; 3] {
        let mut out = [0.0; 3];
        // SAFETY: `point` and `out` hold three values each.
        unsafe { ffi::margen_gfx_matrix_map_point3d(self.raw(), point.as_ptr(), out.as_mut_ptr()) };
        out
    }

    /// The bounding box of the rectangle in the z = 0 plane after the transform, projected back to that plane.
    pub fn map_rect(&self, rect: Rect) -> Rect {
        // SAFETY: plain values in and out.
        Rect::from_raw(unsafe { ffi::margen_gfx_matrix_map_rect(self.raw(), rect.raw()) })
    }

    /// The matrix `progress` of the way (0 to 1) from `from` to `self`, interpolating the decomposed translation,
    /// scale, skew, perspective and rotation (as a quaternion), as CSS transitions do.
    pub fn blend_from(&self, from: &Matrix3D, progress: f64) -> Matrix3D {
        // SAFETY: plain values in and out.
        Matrix3D::from_raw(unsafe { ffi::margen_gfx_matrix_blend(from.raw(), self.raw(), progress) })
    }

    /// The engine's text form, as render tree dumps print it.
    pub fn dump(&self) -> String {
        // SAFETY: plain value in, string out.
        ffi::string_from(|len| unsafe { ffi::margen_gfx_matrix_dump(self.raw(), len) }).unwrap_or_default()
    }

    pub(crate) fn raw(&self) -> ffi::Matrix {
        let mut values = [0.0; 16];
        for (row, chunk) in self.m.iter().zip(values.chunks_mut(4)) {
            chunk.copy_from_slice(row);
        }
        ffi::Matrix { values }
    }

    pub(crate) fn from_raw(raw: ffi::Matrix) -> Matrix3D {
        let mut m = [[0.0; 4]; 4];
        for (row, chunk) in m.iter_mut().zip(raw.values.chunks(4)) {
            row.copy_from_slice(chunk);
        }
        Matrix3D { m }
    }
}

/// One CSS transform function with absolute values. Angles are in degrees, lengths in pixels.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum TransformFunction {
    Translate(f64, f64),
    Scale(f64, f64),
    Rotate(f64),
    Skew(f64, f64),
}

impl TransformFunction {
    fn raw(self) -> ffi::TransformOperation {
        let (kind, values) = match self {
            TransformFunction::Translate(x, y) => (0, [x, y, 0.0, 0.0]),
            TransformFunction::Scale(x, y) => (1, [x, y, 0.0, 0.0]),
            TransformFunction::Rotate(degrees) => (2, [degrees, 0.0, 0.0, 0.0]),
            TransformFunction::Skew(x, y) => (3, [x, y, 0.0, 0.0]),
        };
        ffi::TransformOperation { kind, values }
    }
}

/// The matrix of a CSS transform list: the functions applied left to right, as the `transform` property does.
pub fn transform_list_matrix(functions: &[TransformFunction]) -> Matrix3D {
    let raw: Vec<ffi::TransformOperation> = functions.iter().map(|f| f.raw()).collect();
    let mut out = ffi::Matrix::default();
    // SAFETY: `raw` has `len` operations; `out` is written on success, and every TransformFunction is accepted.
    let ok = unsafe { ffi::margen_gfx_transform_list_apply(raw.as_ptr(), raw.len(), &mut out) };
    assert!(ok, "the engine rejected a transform function");
    Matrix3D::from_raw(out)
}

/// The matrix of the transform list `progress` of the way (0 to 1) from `from` to `to`, as a CSS transition computes
/// it: function by function when the lists match, by matrix decomposition when they do not.
pub fn blend_transform_lists(from: &[TransformFunction], to: &[TransformFunction], progress: f64) -> Matrix3D {
    let from: Vec<ffi::TransformOperation> = from.iter().map(|f| f.raw()).collect();
    let to: Vec<ffi::TransformOperation> = to.iter().map(|f| f.raw()).collect();
    let mut out = ffi::Matrix::default();
    // SAFETY: both lists have their stated lengths; `out` is written on success.
    let ok = unsafe {
        ffi::margen_gfx_transform_list_blend(from.as_ptr(), from.len(), to.as_ptr(), to.len(), progress, &mut out)
    };
    assert!(ok, "the engine rejected a transform function");
    Matrix3D::from_raw(out)
}
