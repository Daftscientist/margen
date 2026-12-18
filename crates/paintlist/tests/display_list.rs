//! Recording: each drawing call on a recorder becomes the display list item WebKit records for it, with the state
//! changes it depends on recorded first, and the list dumps as the engine prints it.

use gfxtypes::{Point, Rect};
use paintlist::{Gradient, GraphicsContext, Path, Recorder, Spread, TextOptions};

const RED: [u8; 4] = [255, 0, 0, 255];
const BLUE: [u8; 4] = [0, 0, 255, 255];

#[test]
fn an_empty_recording_has_no_items() {
    let list = Recorder::new(100.0, 100.0).take();
    assert!(list.is_empty());
    assert_eq!(list.to_text(TextOptions::default()), "");
}

#[test]
fn rectangles_record_their_own_items() {
    let mut recorder = Recorder::new(100.0, 100.0);
    recorder.set_fill_color(RED);
    recorder.fill_rect(Rect::new(10.0, 10.0, 20.0, 30.0));
    recorder.fill_rect_with_color(Rect::new(0.0, 0.0, 5.0, 5.0), BLUE);
    recorder.set_stroke_color(BLUE);
    recorder.set_stroke_thickness(3.0);
    recorder.stroke_rect(Rect::new(1.0, 2.0, 3.0, 4.0), 2.0);
    recorder.clear_rect(Rect::new(50.0, 50.0, 10.0, 10.0));
    let list = recorder.take();
    assert_eq!(
        list.item_names(),
        ["set-inline-fill-color", "fill-rect", "fill-rect-with-color", "set-inline-stroke", "stroke-rect", "clear-rect"]
    );
    // A fill with the current colour carries only its rectangle; the colour is the item before it.
    assert!(list.item_text(1).contains("(rect at (10,10) size 20x30)"), "{}", list.item_text(1));
    assert!(list.item_text(0).contains("#FF0000"), "{}", list.item_text(0));
    // A fill with its own colour does not change the fill colour, so no state item precedes it.
    assert!(list.item_text(2).contains("#0000FF"), "{}", list.item_text(2));
    assert!(list.item_text(4).contains("(line-width 2.00)"), "{}", list.item_text(4));
}

#[test]
fn a_colour_change_without_a_drawing_after_it_is_flushed_when_the_list_is_taken() {
    let mut recorder = Recorder::new(10.0, 10.0);
    recorder.set_fill_color(RED);
    assert_eq!(recorder.take().item_names(), ["set-inline-fill-color"]);
    // The recorder goes on with an empty list and the state it had.
    recorder.fill_rect(Rect::new(0.0, 0.0, 1.0, 1.0));
    assert_eq!(recorder.take().item_names(), ["fill-rect"]);
}

#[test]
fn a_change_that_is_not_a_plain_colour_records_the_whole_state() {
    let mut recorder = Recorder::new(10.0, 10.0);
    recorder.set_alpha(0.5);
    recorder.fill_rect(Rect::new(0.0, 0.0, 1.0, 1.0));
    let list = recorder.take();
    assert_eq!(list.item_names(), ["set-state", "fill-rect"]);
    assert!(list.item_text(0).contains("alpha"), "{}", list.item_text(0));
}

#[test]
fn transforms_clips_and_saved_states_are_items_in_order() {
    let mut recorder = Recorder::new(100.0, 100.0);
    recorder.save();
    recorder.translate(5.0, 6.0);
    recorder.scale(2.0, 2.0);
    // A rotation by zero changes nothing and is not recorded.
    recorder.rotate(0.0);
    recorder.rotate(0.5);
    recorder.clip_rect(Rect::new(0.0, 0.0, 10.0, 10.0));
    recorder.fill_rect(Rect::new(1.0, 1.0, 2.0, 2.0));
    assert!(recorder.restore());
    // Nothing more was saved.
    assert!(!recorder.restore());
    let list = recorder.take();
    assert_eq!(list.item_names(), ["save", "translate", "scale", "rotate", "clip", "fill-rect", "restore"]);
    assert!(list.item_text(1).contains("(x 5.00)") && list.item_text(1).contains("(y 6.00)"), "{}", list.item_text(1));
}

fn triangle_with_curves() -> Path {
    let mut path = Path::new();
    path.move_to(Point::new(0.0, 0.0))
        .line_to(Point::new(40.0, 0.0))
        .quad_to(Point::new(40.0, 20.0), Point::new(20.0, 20.0))
        .cubic_to(Point::new(10.0, 20.0), Point::new(0.0, 10.0), Point::new(0.0, 0.0))
        .close();
    path
}

#[test]
fn paths_keep_their_elements_and_bounds() {
    use paintlist::PathElement::*;
    let path = triangle_with_curves();
    assert_eq!(
        path.elements(),
        [
            MoveTo(Point::new(0.0, 0.0)),
            LineTo(Point::new(40.0, 0.0)),
            QuadTo(Point::new(40.0, 20.0), Point::new(20.0, 20.0)),
            CubicTo(Point::new(10.0, 20.0), Point::new(0.0, 10.0), Point::new(0.0, 0.0)),
            Close,
        ]
    );
    assert!(!path.is_empty());
    assert!(Path::new().is_empty());
    assert_eq!(path.fast_bounding_rect(), Rect::new(0.0, 0.0, 40.0, 20.0));
    assert_eq!(path.bounding_rect(), Rect::new(0.0, 0.0, 40.0, 20.0));

    // A rectangle is kept as one rectangle segment. Walking it as lines is a rasteriser's job: without a paint backend
    // the engine keeps the segment whole, and the walk yields no elements.
    let mut rect = Path::new();
    rect.add_rect(Rect::new(1.0, 2.0, 3.0, 4.0));
    assert_eq!(rect.to_text(), "add rect (1,2) width=3 height=4");
    assert_eq!(rect.elements(), []);

    // Lines and curves transform without a backend; copies are independent.
    let mut scaled = path.clone();
    scaled.transform(&gfxtypes::AffineTransform::new(2.0, 0.0, 0.0, 2.0, 1.0, 0.0));
    assert_eq!(scaled.bounding_rect(), Rect::new(1.0, 0.0, 80.0, 40.0));
    assert_eq!(scaled.elements()[1], LineTo(Point::new(81.0, 0.0)));
    assert_eq!(path.bounding_rect(), Rect::new(0.0, 0.0, 40.0, 20.0));
    // A rectangle segment is transformed by the rasteriser's path; without one it stays as it was.
    let mut moved = rect.clone();
    moved.transform(&gfxtypes::AffineTransform::new(2.0, 0.0, 0.0, 2.0, 0.0, 0.0));
    assert_eq!(moved.bounding_rect(), Rect::new(1.0, 2.0, 3.0, 4.0));
}

#[test]
fn paths_are_recorded_as_values() {
    let mut recorder = Recorder::new(100.0, 100.0);
    let mut path = triangle_with_curves();
    recorder.set_fill_color(RED);
    recorder.fill_path(&path);
    recorder.stroke_path(&path);
    recorder.clip_path(&path, true);
    // Changing the path afterwards does not change what was recorded.
    path.line_to(Point::new(99.0, 99.0));
    let list = recorder.take();
    assert_eq!(list.item_names(), ["set-inline-fill-color", "fill-path", "stroke-path", "clip-path"]);
    let fill = list.item_text(1);
    assert!(fill.contains("move to (0,0)") && fill.contains("add line to (40,0)") && !fill.contains("99"), "{fill}");
    assert!(list.item_text(3).ends_with("(wind-rule EVEN-ODD)"), "{}", list.item_text(3));
}

#[test]
fn gradients_are_recorded_with_their_stops() {
    let mut gradient = Gradient::linear(Point::new(0.0, 0.0), Point::new(100.0, 0.0), Spread::Pad);
    gradient.add_stop(0.0, RED).add_stop(1.0, BLUE);
    assert_eq!(gradient.stop_count(), 2);

    let mut recorder = Recorder::new(100.0, 100.0);
    recorder.fill_rect_with_gradient(Rect::new(0.0, 0.0, 100.0, 10.0), &gradient);
    // As the current fill, a gradient is a full state change.
    recorder.set_fill_gradient(&gradient);
    recorder.fill_rect(Rect::new(0.0, 20.0, 100.0, 10.0));
    let list = recorder.take();
    assert_eq!(list.item_names(), ["fill-rect-with-gradient", "set-state", "fill-rect"]);
    let fill = list.item_text(0);
    assert!(fill.contains("#FF0000") && fill.contains("#0000FF"), "{fill}");
    assert!(list.item_text(1).contains("gradient"), "{}", list.item_text(1));

    let mut radial = Gradient::radial(Point::new(5.0, 5.0), 0.0, Point::new(5.0, 5.0), 5.0, Spread::Repeat);
    radial.add_stop(0.0, BLUE).add_stop(0.5, RED).add_stop(1.0, BLUE);
    let conic = Gradient::conic(Point::new(5.0, 5.0), 0.0);
    let mut recorder = Recorder::new(10.0, 10.0);
    recorder.fill_rect_with_gradient(Rect::new(0.0, 0.0, 10.0, 10.0), &radial);
    recorder.fill_rect_with_gradient(Rect::new(0.0, 0.0, 10.0, 10.0), &conic);
    let list = recorder.take();
    assert_eq!(list.item_names(), ["fill-rect-with-gradient", "fill-rect-with-gradient"]);
    assert_eq!(radial.stop_count(), 3);
}

#[test]
fn the_dump_of_a_list_is_the_engines() {
    let mut recorder = Recorder::new(100.0, 100.0);
    recorder.save();
    recorder.translate(10.0, 10.0);
    recorder.set_fill_color(RED);
    recorder.fill_rect(Rect::new(0.0, 0.0, 20.0, 20.0));
    recorder.restore();
    let list = recorder.take();
    assert_eq!(list.to_text(TextOptions::default()), include_str!("data/display_list.txt"));
}
