//! The Skia backend installs itself in paintlist's registry, once: installing again changes nothing, the null backend
//! cannot replace it, and the engine's backend-dependent answers (paths walked and hit-tested as Skia paths) are
//! Skia's.

use gfxtypes::{Point, Rect};
use paintlist::{Path, PathElement};

#[test]
fn installing_twice_is_a_no_op() {
    assert!(pixpaint::install());
    assert!(pixpaint::install());
    assert!(pixpaint::is_installed());
    assert!(paintlist::has_backend());
    // The registry keeps the first backend: asking for the null one now leaves the Skia one in place.
    paintlist::install_null_backend();
    assert!(pixpaint::is_installed());
    assert!(pixpaint::Surface::new(2, 2).is_some());
}

#[test]
fn paths_are_answered_by_the_skia_backend() {
    assert!(pixpaint::install());
    // Without a backend an ellipse stays one segment that no point is inside; Skia's path answers geometrically.
    let mut ellipse = Path::new();
    ellipse.add_ellipse_in_rect(Rect::new(0.0, 0.0, 20.0, 10.0));
    assert!(ellipse.contains(Point::new(10.0, 5.0), false));
    assert!(ellipse.contains(Point::new(1.0, 5.0), false));
    assert!(!ellipse.contains(Point::new(1.0, 1.0), false));
    assert!(!ellipse.contains(Point::new(25.0, 5.0), false));
    let bounds = ellipse.bounding_rect();
    assert_eq!((bounds.x, bounds.y, bounds.width, bounds.height), (0.0, 0.0, 20.0, 10.0));
    // Walked as Skia walks it: a move, curves around the ellipse, and a close.
    let elements = ellipse.elements();
    assert!(matches!(elements.first(), Some(PathElement::MoveTo(_))), "{elements:?}");
    assert!(matches!(elements.last(), Some(PathElement::Close)), "{elements:?}");
    assert!(elements.len() > 2, "{elements:?}");
}
