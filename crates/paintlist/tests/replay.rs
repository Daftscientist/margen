//! Replay: a recorded list applied to another recorder makes it record the same items; drawing a list into a
//! recorder records one item that holds the list; and a bifurcated context records every call into both of its
//! contexts.

use gfxtypes::{Point, Rect};
use paintlist::{Bifurcated, DisplayList, Gradient, GraphicsContext, Image, Path, Recorder, Spread, TextOptions};

fn draw_scene(context: &mut dyn GraphicsContext) {
    context.save();
    context.translate(4.0, 4.0);
    context.set_fill_color([0, 128, 0, 255]);
    context.fill_rect(Rect::new(0.0, 0.0, 10.0, 10.0));
    let mut path = Path::new();
    path.move_to(Point::new(0.0, 0.0)).line_to(Point::new(10.0, 0.0)).line_to(Point::new(0.0, 10.0)).close();
    context.clip_path(&path, false);
    context.set_stroke_color([0, 0, 255, 255]);
    context.stroke_path(&path);
    let mut gradient = Gradient::linear(Point::new(0.0, 0.0), Point::new(0.0, 10.0), Spread::Reflect);
    gradient.add_stop(0.0, [255, 255, 0, 255]).add_stop(1.0, [0, 255, 255, 128]);
    context.fill_rect_with_gradient(Rect::new(0.0, 0.0, 10.0, 10.0), &gradient);
    let image = Image::from_bgra(1, 1, &[0, 0, 255, 255], false).unwrap();
    context.draw_image(&image, Rect::new(0.0, 0.0, 4.0, 4.0), Rect::new(0.0, 0.0, 1.0, 1.0));
    context.restore();
}

fn without_resource_identifiers(list: &DisplayList) -> String {
    list.to_text(TextOptions::default())
}

#[test]
fn a_replayed_list_records_the_same_items() {
    // Replaying asks the paint backend for the platform's form controls; the null backend answers without a rasteriser.
    paintlist::install_null_backend();
    let mut recorder = Recorder::new(50.0, 50.0);
    draw_scene(&mut recorder);
    let original = recorder.take();
    assert_eq!(
        original.item_names(),
        [
            "save",
            "translate",
            "set-inline-fill-color",
            "fill-rect",
            "clip-path",
            "set-inline-stroke",
            "stroke-path",
            "fill-rect-with-gradient",
            "draw-native-image",
            "restore"
        ]
    );

    let mut copy = Recorder::new(50.0, 50.0);
    original.replay(&mut copy);
    let replayed = copy.take();
    assert_eq!(replayed.item_names(), original.item_names());
    assert_eq!(without_resource_identifiers(&replayed), without_resource_identifiers(&original));

    // Replaying twice appends the items twice.
    original.replay(&mut copy);
    original.replay(&mut copy);
    assert_eq!(copy.take().len(), 2 * original.len());
}

#[test]
fn drawing_a_list_into_a_recorder_records_the_list_itself() {
    paintlist::install_null_backend();
    let mut recorder = Recorder::new(50.0, 50.0);
    draw_scene(&mut recorder);
    let inner = recorder.take();
    let mut outer = Recorder::new(50.0, 50.0);
    outer.translate(1.0, 2.0);
    outer.draw_display_list(&inner);
    let outer = outer.take();
    assert_eq!(outer.item_names(), ["translate", "draw-display-list"]);

    // Replaying the outer list into a third recorder records the same two items: the nested list stays one item.
    let mut third = Recorder::new(50.0, 50.0);
    outer.replay(&mut third);
    assert_eq!(third.take().item_names(), ["translate", "draw-display-list"]);
}

#[test]
fn a_bifurcated_context_records_into_both_contexts() {
    let mut first = Recorder::new(50.0, 50.0);
    let mut second = Recorder::new(50.0, 50.0);
    {
        let mut both = Bifurcated::new(&mut first, &mut second);
        draw_scene(&mut both);
    }
    let (first, second) = (first.take(), second.take());
    let mut alone = Recorder::new(50.0, 50.0);
    draw_scene(&mut alone);
    let alone = alone.take();
    assert_eq!(first.item_names(), alone.item_names());
    assert_eq!(without_resource_identifiers(&first), without_resource_identifiers(&second));
    assert_eq!(without_resource_identifiers(&first), without_resource_identifiers(&alone));
}

#[test]
fn a_list_outlives_what_it_was_recorded_with() {
    paintlist::install_null_backend();
    // The image, gradient and path are dropped by draw_scene; the list holds its own references and copies.
    let mut recorder = Recorder::new(50.0, 50.0);
    draw_scene(&mut recorder);
    let list = recorder.take();
    drop(recorder);
    let mut copy = Recorder::new(50.0, 50.0);
    list.replay(&mut copy);
    assert_eq!(copy.take().item_names(), list.item_names());
}
