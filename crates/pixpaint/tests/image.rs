//! Images: a PNG decoded by the image layer (imgcodec) becomes an image the Skia backend draws, and drawing it three
//! times its size puts each source pixel's colour at the centre of its 3 x 3 block.

mod common;

use common::assert_near;
use gfxtypes::Rect;
use paintlist::{GraphicsContext, Recorder};
use pixpaint::Surface;

fn decoded_png() -> imgcodec::Frame {
    let bytes = std::fs::read(concat!(env!("CARGO_MANIFEST_DIR"), "/tests/data/interlaced-8x8.png")).expect("read the PNG");
    let mut decoder = imgcodec::Decoder::new(&bytes).expect("a PNG decoder");
    decoder.decode_frame(0).expect("the first frame")
}

/// A frame pixel (blue, green, red, alpha) as red, green, blue, alpha.
fn rgba(bgra: [u8; 4]) -> [u8; 4] {
    [bgra[2], bgra[1], bgra[0], bgra[3]]
}

#[test]
fn a_decoded_image_is_drawn_scaled() {
    let frame = decoded_png();
    assert_eq!((frame.width, frame.height), (8, 8));
    let image = pixpaint::image_from_bgra(frame.width, frame.height, &frame.bgra, frame.premultiplied).expect("an image");
    assert_eq!(image.size(), (8, 8));

    // The 8 x 8 image drawn into a 24 x 24 rectangle at (4, 4).
    let mut recorder = Recorder::new(32.0, 32.0);
    recorder.draw_image(&image, Rect::new(4.0, 4.0, 24.0, 24.0), Rect::new(0.0, 0.0, 8.0, 8.0));
    drop(image);
    let list = recorder.take();
    assert_eq!(list.item_names(), ["draw-native-image"]);
    let mut surface = Surface::new(32, 32).unwrap();
    list.replay(&mut surface);
    let pixels = surface.pixels();
    let at = |x: u32, y: u32| -> [u8; 4] { pixels[(y as usize * 32 + x as usize) * 4..][..4].try_into().unwrap() };

    // The centre of each 3 x 3 block maps to the centre of a source pixel, where the bilinear filter the engine uses
    // for scaled images reads that pixel alone. The tolerance covers Skia's fixed-point filtering.
    for y in 0..8 {
        for x in 0..8 {
            let expected = rgba(frame.pixel(x, y));
            assert_near(at(4 + 3 * x + 1, 4 + 3 * y + 1), expected, 1, &format!("block of source pixel ({x}, {y})"));
        }
    }
    // Nothing is drawn outside the destination rectangle.
    for (x, y) in [(3, 3), (28, 15), (15, 28), (0, 31)] {
        assert_eq!(at(x, y), [0, 0, 0, 0], "outside the image at ({x}, {y})");
    }
}

#[test]
fn part_of_an_image_is_drawn_at_its_own_size() {
    let frame = decoded_png();
    let image = pixpaint::image_from_bgra(frame.width, frame.height, &frame.bgra, frame.premultiplied).unwrap();
    // The bottom-right quarter of the image, at (0, 0), one to one: copied exactly.
    let mut surface = Surface::new(4, 4).unwrap();
    surface.draw_image(&image, Rect::new(0.0, 0.0, 4.0, 4.0), Rect::new(4.0, 4.0, 4.0, 4.0));
    for y in 0..4 {
        for x in 0..4 {
            assert_eq!(surface.pixel(x, y), rgba(frame.pixel(4 + x, 4 + y)), "pixel ({x}, {y})");
        }
    }
}

#[test]
fn pixels_must_cover_the_image() {
    assert!(pixpaint::image_from_bgra(2, 2, &[0; 15], false).is_none());
    assert!(pixpaint::image_from_bgra(0, 2, &[], false).is_none());
    let image = pixpaint::image_from_bgra(1, 1, &[0, 128, 255, 255], false).expect("a one-pixel image");
    // Blue, green, red, alpha in; red, green, blue, alpha out: opaque orange.
    assert_eq!(image.single_color(), Some([255, 128, 0, 255]));
}

#[test]
fn an_image_a_host_wrapped_itself_is_not_drawn_by_skia() {
    // paintlist::Image::from_bgra wraps pixels in a backend of the host's, which holds no Skia image; the Skia
    // context draws only its own backend's images (see pixpaint::image_from_bgra).
    let host = paintlist::Image::from_bgra(1, 1, &[0, 0, 255, 255], false).unwrap();
    let mut surface = Surface::new(4, 4).unwrap();
    surface.draw_image(&host, Rect::new(0.0, 0.0, 4.0, 4.0), Rect::new(0.0, 0.0, 1.0, 1.0));
    assert!(surface.pixels().iter().all(|&byte| byte == 0));
}
