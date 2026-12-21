//! The text forms render tree dumps and test expectations print for these values. They are compared as fixed
//! strings because layout test results depend on them byte for byte.

use gfxtypes::{AffineTransform, Color, IntRect, LayoutRect, LayoutUnit, Matrix3D, Rect};

#[test]
fn rects() {
    assert_eq!(Rect::new(0.0, 0.0, 10.0, 20.0).dump(), "(0,0) width=10 height=20");
    // Fractions print with two decimals; whole numbers without any.
    assert_eq!(Rect::new(1.5, 0.0, 10.25, 3.0).dump(), "(1.50,0) width=10.25 height=3");
    assert_eq!(IntRect::new(-1, 2, 3, 4).dump(), "(-1,2) width=3 height=4");
    // A layout rectangle prints as the float rectangle of its exact value.
    let px = LayoutUnit::from_f32;
    assert_eq!(LayoutRect::new(px(0.5), px(1.0), px(10.0), px(2.25)).dump(), "(0.50,1) width=10 height=2.25");
}

#[test]
fn transforms() {
    assert_eq!(AffineTransform::IDENTITY.dump(), "identity");
    assert_eq!(
        AffineTransform::new(2.0, 0.0, 0.0, 2.0, 10.0, 20.0).dump(),
        "{m=((2.00,0.00)(0.00,2.00)) t=(10.00,20.00)}"
    );
    let m = Matrix3D::IDENTITY.translate3d(5.0, 6.0, 7.0);
    assert_eq!(
        m.dump(),
        "\n  [1.00 0.00 0.00 0.00]\n  [0.00 1.00 0.00 0.00]\n  [0.00 0.00 1.00 0.00]\n  [5.00 6.00 7.00 1.00]"
    );
}

#[test]
fn colors() {
    assert_eq!(Color::rgba(0x12, 0xab, 0xff, 0xff).dump(), "#12ABFF");
    assert_eq!(Color::rgba(0, 0, 0, 0).dump(), "#00000000");
}
