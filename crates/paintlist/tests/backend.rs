//! The paint backend registry: this crate draws nothing itself, and answers the rasteriser's questions without one.

use gfxtypes::{Point, Rect};
use paintlist::Path;

#[test]
fn paths_answer_without_a_rasteriser() {
    let mut path = Path::new();
    path.add_rect(Rect::new(0.0, 0.0, 10.0, 10.0));
    // Nothing installs a backend behind the program's back.
    assert!(!paintlist::has_backend());
    // Whether a point is inside is a rasteriser's question; with none installed the answer is no.
    assert!(!path.contains(Point::new(5.0, 5.0), false));
    // Installing the null backend is allowed once per process and harmless after that.
    paintlist::install_null_backend();
    paintlist::install_null_backend();
    assert!(paintlist::has_backend());
    assert!(!path.contains(Point::new(5.0, 5.0), false));
    // Bounds are the engine's own geometry and need no backend.
    assert_eq!(path.bounding_rect(), Rect::new(0.0, 0.0, 10.0, 10.0));
}
