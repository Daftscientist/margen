//! SVG `preserveAspectRatio` fitting by the engine.

use gfxtypes::{AffineTransform, Align, MeetOrSlice, PreserveAspectRatio, Rect};

#[test]
fn view_box_meet_slice_and_none() {
    let view_box = Rect::new(0.0, 0.0, 100.0, 50.0);
    // meet: scale 2 to fit the width, centred vertically ((200 - 100) / 2 = 50).
    let meet = PreserveAspectRatio::default().view_box_transform(view_box, 200.0, 200.0);
    assert_eq!(meet, AffineTransform::new(2.0, 0.0, 0.0, 2.0, 0.0, 50.0));
    // slice: scale 4 to cover the height, centred horizontally ((200 - 400) / 2 = -100).
    let slice =
        PreserveAspectRatio::new(Align::XMidYMid, MeetOrSlice::Slice).view_box_transform(view_box, 200.0, 200.0);
    assert_eq!(slice, AffineTransform::new(4.0, 0.0, 0.0, 4.0, -100.0, 0.0));
    // xMaxYMax meet: pushed to the bottom.
    let bottom =
        PreserveAspectRatio::new(Align::XMaxYMax, MeetOrSlice::Meet).view_box_transform(view_box, 200.0, 200.0);
    assert_eq!(bottom, AffineTransform::new(2.0, 0.0, 0.0, 2.0, 0.0, 100.0));
    // none: stretched.
    let none = PreserveAspectRatio::new(Align::None, MeetOrSlice::Meet).view_box_transform(view_box, 200.0, 200.0);
    assert_eq!(none, AffineTransform::new(2.0, 0.0, 0.0, 4.0, 0.0, 0.0));
    // A view box that does not start at the origin is moved there first.
    let shifted = PreserveAspectRatio::default().view_box_transform(Rect::new(10.0, 20.0, 100.0, 100.0), 100.0, 100.0);
    assert_eq!(shifted, AffineTransform::new(1.0, 0.0, 0.0, 1.0, -10.0, -20.0));
}

#[test]
fn image_fitting() {
    let destination = Rect::new(0.0, 0.0, 200.0, 200.0);
    let source = Rect::new(0.0, 0.0, 100.0, 50.0);
    // meet: the destination shrinks to the image's 2:1 shape, centred.
    let (dest, src) = PreserveAspectRatio::default().fit(destination, source);
    assert_eq!(dest, Rect::new(0.0, 50.0, 200.0, 100.0));
    assert_eq!(src, source);
    // slice: the image is cropped to the destination's square shape, centred.
    let (dest, src) = PreserveAspectRatio::new(Align::XMidYMid, MeetOrSlice::Slice).fit(destination, source);
    assert_eq!(dest, destination);
    assert_eq!(src, Rect::new(25.0, 0.0, 50.0, 50.0));
    // none: nothing changes.
    let (dest, src) = PreserveAspectRatio::new(Align::None, MeetOrSlice::Meet).fit(destination, source);
    assert_eq!((dest, src), (destination, source));
}
