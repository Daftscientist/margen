//! Transforms composed, inverted, applied and interpolated by the engine.

use gfxtypes::{
    blend_transform_lists, transform_list_matrix, AffineTransform, Matrix3D, Point, Rect, TransformFunction,
};

fn close(a: f64, b: f64) -> bool {
    (a - b).abs() < 1e-9
}

fn point_close(p: Point, x: f32, y: f32) -> bool {
    (p.x - x).abs() < 1e-4 && (p.y - y).abs() < 1e-4
}

#[test]
fn affine_composition_applies_the_newest_operation_first() {
    // translate(10, 20) then scale(2): a point is scaled, then translated.
    let t = AffineTransform::IDENTITY.translate(10.0, 20.0).scale(2.0, 2.0);
    assert_eq!(t, AffineTransform::new(2.0, 0.0, 0.0, 2.0, 10.0, 20.0));
    assert!(point_close(t.map_point(Point::new(1.0, 1.0)), 12.0, 22.0));

    // multiply(other) applies `other` first.
    let scale = AffineTransform::IDENTITY.scale(3.0, 3.0);
    let shift = AffineTransform::IDENTITY.translate(5.0, 0.0);
    assert!(point_close(shift.multiply(&scale).map_point(Point::new(1.0, 0.0)), 8.0, 0.0));
    assert!(point_close(scale.multiply(&shift).map_point(Point::new(1.0, 0.0)), 18.0, 0.0));
}

#[test]
fn affine_rotation_inverse_and_rect_mapping() {
    let quarter = AffineTransform::IDENTITY.rotate(90.0);
    assert!(point_close(quarter.map_point(Point::new(1.0, 0.0)), 0.0, 1.0));

    let t = AffineTransform::IDENTITY.translate(7.0, -3.0).rotate(30.0).scale(2.0, 0.5);
    let inverse = t.inverse().expect("invertible");
    let p = Point::new(3.0, 4.0);
    assert!(point_close(inverse.map_point(t.map_point(p)), 3.0, 4.0));
    assert!(AffineTransform::new(1.0, 2.0, 2.0, 4.0, 0.0, 0.0).inverse().is_none(), "a singular matrix has no inverse");

    // A unit square rotated 45 degrees about the origin spans sqrt(2) in both directions.
    let bounds = AffineTransform::IDENTITY.rotate(45.0).map_rect(Rect::new(0.0, 0.0, 1.0, 1.0));
    let half = std::f32::consts::FRAC_1_SQRT_2;
    assert!((bounds.x + half).abs() < 1e-5 && bounds.y.abs() < 1e-5, "{bounds:?}");
    assert!((bounds.width - 2.0 * half).abs() < 1e-5 && (bounds.height - 2.0 * half).abs() < 1e-5, "{bounds:?}");
}

#[test]
fn matrix3d_matches_the_affine_transform_in_2d() {
    let affine = AffineTransform::IDENTITY.translate(4.0, 5.0).rotate(90.0);
    let matrix = Matrix3D::IDENTITY.translate3d(4.0, 5.0, 0.0).rotate3d(0.0, 0.0, 1.0, 90.0);
    assert!(matrix.is_affine());
    let expected = Matrix3D::from(affine);
    for row in 0..4 {
        for column in 0..4 {
            assert!((matrix.m[row][column] - expected.m[row][column]).abs() < 1e-12, "m{}{}", row + 1, column + 1);
        }
    }
}

#[test]
fn perspective_divides_by_depth() {
    let m = Matrix3D::IDENTITY.perspective(100.0);
    assert!(!m.is_affine());
    // At z = 50 with perspective 100, w = 1 - 50/100 = 0.5, so x doubles.
    let p = m.map_point3d([10.0, 0.0, 50.0]);
    assert!((p[0] - 20.0).abs() < 1e-4 && p[1].abs() < 1e-9, "{p:?}");
    // The z = 0 plane is unchanged.
    let r = m.map_rect(Rect::new(1.0, 2.0, 3.0, 4.0));
    assert_eq!(r, Rect::new(1.0, 2.0, 3.0, 4.0));
}

#[test]
fn matrix3d_inverse_and_composition() {
    let m = Matrix3D::IDENTITY.translate3d(1.0, 2.0, 3.0).scale3d(2.0, 4.0, 8.0).rotate3d(1.0, 1.0, 0.0, 33.0);
    let inverse = m.inverse().expect("invertible");
    let product = m.multiply(&inverse);
    for row in 0..4 {
        for column in 0..4 {
            let identity = if row == column { 1.0 } else { 0.0 };
            assert!(
                (product.m[row][column] - identity).abs() < 1e-9,
                "m{}{} = {}",
                row + 1,
                column + 1,
                product.m[row][column]
            );
        }
    }
    assert!(Matrix3D::IDENTITY.scale3d(1.0, 0.0, 1.0).inverse().is_none());
}

#[test]
fn matrices_blend_by_decomposition() {
    let to = Matrix3D::IDENTITY.translate3d(100.0, 0.0, 0.0).scale3d(3.0, 3.0, 1.0);
    let mid = to.blend_from(&Matrix3D::IDENTITY, 0.5);
    assert!(close(mid.m[3][0], 50.0), "translation interpolates linearly: {:?}", mid.m);
    assert!(close(mid.m[0][0], 2.0) && close(mid.m[1][1], 2.0), "scale interpolates linearly: {:?}", mid.m);

    // Rotation interpolates as an angle (by quaternion), not component-wise: halfway to 90 degrees is 45.
    let quarter = Matrix3D::IDENTITY.rotate3d(0.0, 0.0, 1.0, 90.0);
    let eighth = quarter.blend_from(&Matrix3D::IDENTITY, 0.5);
    let half = std::f64::consts::FRAC_1_SQRT_2;
    assert!((eighth.m[0][0] - half).abs() < 1e-9 && (eighth.m[0][1] - half).abs() < 1e-9, "{:?}", eighth.m);
}

#[test]
fn transform_lists_apply_left_to_right() {
    // translate(10px, 0) rotate(90deg): the point is rotated, then translated.
    let m = transform_list_matrix(&[TransformFunction::Translate(10.0, 0.0), TransformFunction::Rotate(90.0)]);
    let p = m.map_point3d([1.0, 0.0, 0.0]);
    assert!((p[0] - 10.0).abs() < 1e-9 && (p[1] - 1.0).abs() < 1e-9, "{p:?}");

    let skew = transform_list_matrix(&[TransformFunction::Skew(45.0, 0.0)]);
    let p = skew.map_point3d([0.0, 1.0, 0.0]);
    assert!((p[0] - 1.0).abs() < 1e-9, "skewX(45deg) moves (0, 1) to (1, 1): {p:?}");
}

#[test]
fn transform_lists_blend_function_by_function() {
    // rotate(0) to rotate(90deg) at 0.5 is rotate(45deg).
    let m = blend_transform_lists(&[TransformFunction::Rotate(0.0)], &[TransformFunction::Rotate(90.0)], 0.5);
    let half = std::f64::consts::FRAC_1_SQRT_2;
    assert!((m.m[0][0] - half).abs() < 1e-9 && (m.m[0][1] - half).abs() < 1e-9, "{:?}", m.m);

    // rotate(0) to rotate(360deg) at 0.5 is a half turn: matching functions blend their angles, not their matrices.
    let m = blend_transform_lists(&[TransformFunction::Rotate(0.0)], &[TransformFunction::Rotate(360.0)], 0.5);
    assert!((m.m[0][0] + 1.0).abs() < 1e-9, "{:?}", m.m);

    let m = blend_transform_lists(
        &[TransformFunction::Translate(0.0, 0.0), TransformFunction::Scale(1.0, 1.0)],
        &[TransformFunction::Translate(40.0, 20.0), TransformFunction::Scale(3.0, 5.0)],
        0.25,
    );
    assert!(close(m.m[3][0], 10.0) && close(m.m[3][1], 5.0), "{:?}", m.m);
    assert!(close(m.m[0][0], 1.5) && close(m.m[1][1], 2.0), "{:?}", m.m);
}
