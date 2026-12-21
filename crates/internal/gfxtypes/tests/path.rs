//! Path segments measured by the engine: end points, exact bounds and the fast bounds that include control points.

use gfxtypes::{PathBuilder, Point, Rect, Segment};
use std::f32::consts::PI;

fn rect_close(actual: Rect, expected: Rect) {
    let ok = (actual.x - expected.x).abs() < 1e-3
        && (actual.y - expected.y).abs() < 1e-3
        && (actual.width - expected.width).abs() < 1e-3
        && (actual.height - expected.height).abs() < 1e-3;
    assert!(ok, "{actual:?} is not {expected:?}");
}

#[test]
fn polygon_bounds_and_close() {
    let path = PathBuilder::new().move_to(2.0, 3.0).line_to(12.0, 3.0).line_to(12.0, 8.0).close();
    rect_close(path.bounding_rect(), Rect::new(2.0, 3.0, 10.0, 5.0));
    rect_close(path.fast_bounding_rect(), Rect::new(2.0, 3.0, 10.0, 5.0));
    // Closing returns to the start of the subpath.
    assert_eq!(path.end_point(), Point::new(2.0, 3.0));
    assert_eq!(PathBuilder::new().move_to(2.0, 3.0).line_to(12.0, 3.0).end_point(), Point::new(12.0, 3.0));
}

#[test]
fn curves_have_tight_exact_bounds() {
    // A quadratic from (0,0) to (100,0) pulled up by (50,100) peaks at y = 50.
    let quad = PathBuilder::new().move_to(0.0, 0.0).quad_to(50.0, 100.0, 100.0, 0.0);
    rect_close(quad.bounding_rect(), Rect::new(0.0, 0.0, 100.0, 50.0));
    rect_close(quad.fast_bounding_rect(), Rect::new(0.0, 0.0, 100.0, 100.0));

    // A cubic with both controls at height 100 peaks at 75.
    let cubic = PathBuilder::new().move_to(0.0, 0.0).cubic_to(0.0, 100.0, 100.0, 100.0, 100.0, 0.0);
    rect_close(cubic.bounding_rect(), Rect::new(0.0, 0.0, 100.0, 75.0));
    rect_close(cubic.fast_bounding_rect(), Rect::new(0.0, 0.0, 100.0, 100.0));
    assert_eq!(cubic.end_point(), Point::new(100.0, 0.0));
}

#[test]
fn shapes_arcs_and_ellipses() {
    let rect = PathBuilder::new().push(Segment::Rect(Rect::new(5.0, 5.0, 10.0, 20.0)));
    rect_close(rect.bounding_rect(), Rect::new(5.0, 5.0, 10.0, 20.0));

    let circle = PathBuilder::new().push(Segment::Arc {
        center: Point::new(0.0, 0.0),
        radius: 10.0,
        start_angle: 0.0,
        end_angle: 2.0 * PI,
        counterclockwise: false,
    });
    rect_close(circle.bounding_rect(), Rect::new(-10.0, -10.0, 20.0, 20.0));

    // The lower half of a circle, clockwise in screen coordinates (y down) from angle 0 to pi.
    let lower = PathBuilder::new().push(Segment::Arc {
        center: Point::new(0.0, 0.0),
        radius: 10.0,
        start_angle: 0.0,
        end_angle: PI,
        counterclockwise: false,
    });
    rect_close(lower.bounding_rect(), Rect::new(-10.0, 0.0, 20.0, 10.0));
    let end = lower.end_point();
    assert!((end.x + 10.0).abs() < 1e-3 && end.y.abs() < 1e-3, "{end:?}");

    let ellipse = PathBuilder::new().push(Segment::Ellipse {
        center: Point::new(50.0, 50.0),
        radius_x: 20.0,
        radius_y: 10.0,
        rotation: 0.0,
        start_angle: 0.0,
        end_angle: 2.0 * PI,
        counterclockwise: false,
    });
    // The engine measures ellipses only for the fast bounds (PathEllipse::extendBoundingRect is a FIXME upstream
    // that adds the current point alone); unrotated, the fast bounds are exact.
    rect_close(ellipse.fast_bounding_rect(), Rect::new(30.0, 40.0, 40.0, 20.0));
}

#[test]
fn empty_path_bounds_are_its_current_point() {
    rect_close(PathBuilder::new().bounding_rect(), Rect::new(0.0, 0.0, 0.0, 0.0));
    rect_close(PathBuilder::new().move_to(7.0, 9.0).bounding_rect(), Rect::new(7.0, 9.0, 0.0, 0.0));
}

#[test]
fn segment_dumps() {
    assert_eq!(Segment::MoveTo(Point::new(1.0, 2.5)).dump(), "move to (1,2.50)");
    assert_eq!(Segment::LineTo(Point::new(3.0, 4.0)).dump(), "add line to (3,4)");
    assert_eq!(Segment::Rect(Rect::new(0.0, 0.0, 5.0, 6.0)).dump(), "add rect (0,0) width=5 height=6");
    assert_eq!(Segment::CloseSubpath.dump(), "close subpath");
}
