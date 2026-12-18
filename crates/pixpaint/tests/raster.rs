//! Display lists recorded with paintlist, replayed into a Skia raster surface, checked pixel by pixel: rectangles,
//! paths, a linear gradient, transforms and clips. Shapes sit on whole pixels, so every checked pixel is either fully
//! covered or not covered at all and its value is exact; only gradient samples have a tolerance, for Skia's
//! interpolation and dithering.

mod common;

use common::{assert_near, write_png};
use gfxtypes::{Point, Rect};
use paintlist::{DisplayList, Gradient, GraphicsContext, Path, Recorder, Spread};
use pixpaint::Surface;

const RED: [u8; 4] = [255, 0, 0, 255];
const GREEN: [u8; 4] = [0, 128, 0, 255];
const BLUE: [u8; 4] = [0, 0, 255, 255];
const CLEAR: [u8; 4] = [0, 0, 0, 0];

/// Replays `list` into a new `width` x `height` surface and returns the surface.
fn replay(list: &DisplayList, width: u32, height: u32) -> Surface {
    let mut surface = Surface::new(width, height).expect("a surface");
    list.replay(&mut surface);
    surface
}

/// The pixel at (`x`, `y`) of `pixels`, a `width`-pixel-wide RGBA buffer.
fn at(pixels: &[u8], width: u32, x: u32, y: u32) -> [u8; 4] {
    let at = (y as usize * width as usize + x as usize) * 4;
    pixels[at..at + 4].try_into().unwrap()
}

#[test]
fn a_new_surface_is_transparent_black() {
    let surface = Surface::new(7, 3).expect("a surface");
    assert_eq!(surface.size(), (7, 3));
    assert!(surface.pixels().iter().all(|&byte| byte == 0));
    assert!(Surface::new(0, 3).is_none());
}

#[test]
fn filled_and_stroked_rectangles() {
    let mut recorder = Recorder::new(40.0, 40.0);
    recorder.fill_rect_with_color(Rect::new(5.0, 5.0, 10.0, 10.0), RED);
    // A 2-pixel stroke is centred on the rectangle's edges: x 19 to 21 on the left, 34 to 36 on the right.
    recorder.set_stroke_color(BLUE);
    recorder.stroke_rect(Rect::new(20.0, 5.0, 15.0, 15.0), 2.0);
    let surface = replay(&recorder.take(), 40, 40);
    let pixels = surface.pixels();

    for (x, y) in [(5, 5), (14, 5), (5, 14), (14, 14), (10, 10)] {
        assert_eq!(at(&pixels, 40, x, y), RED, "filled rectangle at ({x}, {y})");
    }
    for (x, y) in [(4, 10), (15, 10), (10, 4), (10, 15)] {
        assert_eq!(at(&pixels, 40, x, y), CLEAR, "outside the filled rectangle at ({x}, {y})");
    }
    for (x, y) in [(19, 12), (20, 12), (34, 12), (35, 12), (27, 4), (27, 5), (27, 19), (27, 20)] {
        assert_eq!(at(&pixels, 40, x, y), BLUE, "stroke at ({x}, {y})");
    }
    for (x, y) in [(18, 12), (21, 12), (27, 12), (33, 12), (36, 12), (27, 3), (27, 6), (27, 21)] {
        assert_eq!(at(&pixels, 40, x, y), CLEAR, "off the stroke at ({x}, {y})");
    }
}

#[test]
fn a_filled_and_a_stroked_path() {
    // A right triangle with its corner at the origin, filled; then a square outline stroked 2 pixels wide.
    let mut triangle = Path::new();
    triangle.move_to(Point::new(0.0, 0.0)).line_to(Point::new(30.0, 0.0)).line_to(Point::new(0.0, 30.0)).close();
    let mut square = Path::new();
    square.add_rect(Rect::new(40.0, 10.0, 10.0, 10.0));

    let mut recorder = Recorder::new(60.0, 40.0);
    recorder.set_fill_color(GREEN);
    recorder.fill_path(&triangle);
    recorder.set_stroke_color(RED);
    recorder.set_stroke_thickness(2.0);
    recorder.stroke_path(&square);
    let surface = replay(&recorder.take(), 60, 40);
    let pixels = surface.pixels();

    // Inside the triangle (x + y < 29 keeps the whole pixel inside), and well outside it (x + y > 31).
    for (x, y) in [(0, 0), (10, 10), (27, 0), (0, 27), (5, 20)] {
        assert_eq!(at(&pixels, 60, x, y), GREEN, "inside the triangle at ({x}, {y})");
    }
    for (x, y) in [(20, 20), (29, 29), (16, 16)] {
        assert_eq!(at(&pixels, 60, x, y), CLEAR, "outside the triangle at ({x}, {y})");
    }
    // The square's outline covers x 39..41 and 49..51, y 9..11 and 19..21.
    for (x, y) in [(39, 15), (40, 15), (49, 15), (50, 15), (45, 9), (45, 10), (45, 19), (45, 20)] {
        assert_eq!(at(&pixels, 60, x, y), RED, "outline at ({x}, {y})");
    }
    for (x, y) in [(38, 15), (41, 15), (45, 15), (48, 15), (51, 15)] {
        assert_eq!(at(&pixels, 60, x, y), CLEAR, "off the outline at ({x}, {y})");
    }
}

#[test]
fn a_linear_gradient_interpolates_between_its_stops() {
    // Red at x = 0 to blue at x = 100, filled two ways: through the backend's gradient fill (fill_rect_with_gradient)
    // and as the fill of a path (the gradient as a Skia shader).
    let mut gradient = Gradient::linear(Point::new(0.0, 0.0), Point::new(100.0, 0.0), Spread::Pad);
    gradient.add_stop(0.0, RED).add_stop(1.0, BLUE);
    let mut lower = Path::new();
    lower.add_rect(Rect::new(0.0, 10.0, 100.0, 10.0));

    let mut recorder = Recorder::new(100.0, 20.0);
    recorder.fill_rect_with_gradient(Rect::new(0.0, 0.0, 100.0, 10.0), &gradient);
    recorder.set_fill_gradient(&gradient);
    recorder.fill_path(&lower);
    let surface = replay(&recorder.take(), 100, 20);
    let pixels = surface.pixels();

    for y in [2, 15] {
        for x in [0u32, 10, 25, 50, 75, 90, 99] {
            // The pixel's centre is at x + 0.5; the colour is interpolated in sRGB.
            let t = (x as f32 + 0.5) / 100.0;
            let expected = [(255.0 * (1.0 - t)).round() as u8, 0, (255.0 * t).round() as u8, 255];
            assert_near(at(&pixels, 100, x, y), expected, 2, &format!("gradient at ({x}, {y})"));
        }
    }
}

#[test]
fn transforms_move_scale_and_rotate_what_is_drawn() {
    let mut recorder = Recorder::new(80.0, 40.0);
    // A 5 x 5 square, moved to (10, 10) and doubled: (10, 10) to (20, 20).
    recorder.save();
    recorder.translate(10.0, 10.0);
    recorder.scale(2.0, 2.0);
    recorder.fill_rect_with_color(Rect::new(0.0, 0.0, 5.0, 5.0), RED);
    recorder.restore();
    // A 10 x 5 rectangle turned a quarter turn clockwise about (70, 10): x = 70 - y', y = 10 + x', so it covers
    // x 65 to 70 and y 10 to 20.
    recorder.save();
    recorder.translate(70.0, 10.0);
    recorder.rotate(std::f32::consts::FRAC_PI_2);
    recorder.fill_rect_with_color(Rect::new(0.0, 0.0, 10.0, 5.0), BLUE);
    recorder.restore();
    // After the restores the transform is the identity again.
    recorder.fill_rect_with_color(Rect::new(30.0, 30.0, 2.0, 2.0), GREEN);
    let surface = replay(&recorder.take(), 80, 40);
    let pixels = surface.pixels();

    for (x, y) in [(10, 10), (19, 19), (15, 15)] {
        assert_eq!(at(&pixels, 80, x, y), RED, "scaled square at ({x}, {y})");
    }
    for (x, y) in [(9, 15), (20, 15), (15, 20), (2, 2)] {
        assert_eq!(at(&pixels, 80, x, y), CLEAR, "outside the scaled square at ({x}, {y})");
    }
    // A quarter turn in floating point is not exact, so the rectangle's edge pixels are left out.
    for (x, y) in [(66, 11), (68, 18), (67, 15)] {
        assert_eq!(at(&pixels, 80, x, y), BLUE, "rotated rectangle at ({x}, {y})");
    }
    for (x, y) in [(63, 15), (71, 15), (67, 8), (67, 21), (72, 12)] {
        assert_eq!(at(&pixels, 80, x, y), CLEAR, "outside the rotated rectangle at ({x}, {y})");
    }
    assert_eq!(at(&pixels, 80, 31, 31), GREEN);
    assert_eq!(at(&pixels, 80, 32, 32), CLEAR);
}

#[test]
fn clips_limit_drawing_until_restored() {
    let mut circle = Path::new();
    circle.add_ellipse_in_rect(Rect::new(40.0, 0.0, 20.0, 20.0));

    let mut recorder = Recorder::new(60.0, 40.0);
    // A rectangle clip: only (10, 0) to (20, 10) of the 30 x 20 fill shows.
    recorder.save();
    recorder.clip_rect(Rect::new(10.0, 0.0, 10.0, 10.0));
    recorder.fill_rect_with_color(Rect::new(0.0, 0.0, 30.0, 20.0), RED);
    recorder.restore();
    // A path clip: a circle of radius 10 around (50, 10).
    recorder.save();
    recorder.clip_path(&circle, false);
    recorder.fill_rect_with_color(Rect::new(40.0, 0.0, 20.0, 20.0), BLUE);
    recorder.restore();
    // The clips are gone after the restores.
    recorder.fill_rect_with_color(Rect::new(0.0, 30.0, 60.0, 10.0), GREEN);
    let surface = replay(&recorder.take(), 60, 40);
    let pixels = surface.pixels();

    for (x, y) in [(10, 0), (19, 9), (15, 5)] {
        assert_eq!(at(&pixels, 60, x, y), RED, "inside the rectangle clip at ({x}, {y})");
    }
    for (x, y) in [(9, 5), (20, 5), (15, 10), (0, 0), (29, 19)] {
        assert_eq!(at(&pixels, 60, x, y), CLEAR, "clipped away at ({x}, {y})");
    }
    for (x, y) in [(50, 10), (45, 10), (54, 10), (50, 2), (50, 17)] {
        assert_eq!(at(&pixels, 60, x, y), BLUE, "inside the circle clip at ({x}, {y})");
    }
    // The corners of the circle's square are more than 10 pixels from its centre.
    for (x, y) in [(40, 0), (59, 0), (40, 19), (59, 19)] {
        assert_eq!(at(&pixels, 60, x, y), CLEAR, "outside the circle clip at ({x}, {y})");
    }
    for x in [0, 30, 59] {
        assert_eq!(at(&pixels, 60, x, 35), GREEN, "unclipped fill at ({x}, 35)");
    }
}

#[test]
fn drawing_directly_and_replaying_give_the_same_pixels() {
    fn draw(context: &mut dyn GraphicsContext) {
        context.fill_rect_with_color(Rect::new(0.0, 0.0, 32.0, 32.0), [255, 255, 255, 255]);
        context.save();
        context.translate(4.0, 4.0);
        context.set_fill_color([200, 100, 50, 255]);
        let mut path = Path::new();
        path.move_to(Point::new(0.0, 0.0)).quad_to(Point::new(24.0, 0.0), Point::new(24.0, 24.0)).close();
        context.fill_path(&path);
        context.restore();
    }
    let mut direct = Surface::new(32, 32).unwrap();
    draw(&mut direct);
    let mut recorder = Recorder::new(32.0, 32.0);
    draw(&mut recorder);
    let replayed = replay(&recorder.take(), 32, 32);
    assert_eq!(direct.pixels(), replayed.pixels());

    // A list drawn as a nested list (one draw-display-list item) gives the same pixels too.
    let mut inner = Recorder::new(32.0, 32.0);
    draw(&mut inner);
    let mut outer = Recorder::new(32.0, 32.0);
    outer.draw_display_list(&inner.take());
    let outer = outer.take();
    assert_eq!(outer.item_names(), ["draw-display-list"]);
    assert_eq!(replay(&outer, 32, 32).pixels(), direct.pixels());
}

/// Draws one picture with every kind of item above and writes it as `target/tmp/pixpaint/scene.png` for people to
/// look at (the test does not compare the file); then checks a few of its pixels.
#[test]
fn a_scene_is_written_as_a_png_for_people_to_look_at() {
    let mut recorder = Recorder::new(120.0, 80.0);
    recorder.fill_rect_with_color(Rect::new(0.0, 0.0, 120.0, 80.0), [255, 255, 255, 255]);
    let mut gradient = Gradient::linear(Point::new(0.0, 0.0), Point::new(120.0, 0.0), Spread::Pad);
    gradient.add_stop(0.0, [255, 200, 0, 255]).add_stop(1.0, [0, 100, 255, 255]);
    recorder.fill_rect_with_gradient(Rect::new(0.0, 60.0, 120.0, 20.0), &gradient);
    recorder.fill_rect_with_color(Rect::new(10.0, 10.0, 30.0, 30.0), RED);
    recorder.set_stroke_color(BLUE);
    recorder.stroke_rect(Rect::new(50.0, 10.0, 30.0, 30.0), 4.0);
    let mut circle = Path::new();
    circle.add_ellipse_in_rect(Rect::new(88.0, 8.0, 24.0, 24.0));
    recorder.set_fill_color(GREEN);
    recorder.fill_path(&circle);
    recorder.save();
    recorder.translate(25.0, 50.0);
    recorder.rotate(std::f32::consts::FRAC_PI_4);
    recorder.fill_rect_with_color(Rect::new(-5.0, -5.0, 10.0, 10.0), [128, 0, 128, 255]);
    recorder.restore();
    let surface = replay(&recorder.take(), 120, 80);
    let pixels = surface.pixels();

    let path = write_png("scene.png", 120, 80, &pixels);
    println!("wrote {}", path.display());
    assert!(path.is_file());

    assert_eq!(at(&pixels, 120, 25, 25), RED);
    assert_eq!(at(&pixels, 120, 65, 25), [255, 255, 255, 255]);
    assert_eq!(at(&pixels, 120, 50, 25), BLUE);
    assert_eq!(at(&pixels, 120, 100, 20), GREEN);
    assert_eq!(at(&pixels, 120, 25, 50), [128, 0, 128, 255]);
}
