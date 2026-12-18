//! Images: a picture decoded by the image layer (imgcodec) becomes a drawable image whose pixels a paint backend
//! draws; recording a drawing of it keeps a reference in the display list.

use gfxtypes::Rect;
use paintlist::{GraphicsContext, Image, Recorder, TextOptions};

fn decoded_png() -> imgcodec::Frame {
    let bytes = std::fs::read(concat!(env!("CARGO_MANIFEST_DIR"), "/tests/data/interlaced-8x8.png")).expect("read the PNG");
    let mut decoder = imgcodec::Decoder::new(&bytes).expect("a PNG decoder");
    decoder.decode_frame(0).expect("the first frame")
}

#[test]
fn a_decoded_frame_becomes_a_drawable_image() {
    let frame = decoded_png();
    assert_eq!((frame.width, frame.height), (8, 8));
    let image = Image::from_bgra(frame.width, frame.height, &frame.bgra, frame.premultiplied).expect("an image");
    assert_eq!(image.size(), (8, 8));
    let opaque = frame.bgra.chunks(4).all(|pixel| pixel[3] == 255);
    assert_eq!(image.has_alpha(), !opaque);
    // Only a one-pixel image has a single colour.
    assert_eq!(image.single_color(), None);
}

#[test]
fn pixels_must_cover_the_image() {
    assert!(Image::from_bgra(2, 2, &[0; 15], false).is_none());
    assert!(Image::from_bgra(2, 2, &[0; 16], false).is_some());
}

#[test]
fn a_one_pixel_image_has_a_single_colour() {
    // Blue, green, red, alpha: opaque orange.
    let image = Image::from_bgra(1, 1, &[0, 128, 255, 255], false).unwrap();
    assert_eq!(image.single_color(), Some([255, 128, 0, 255]));
    assert!(!image.has_alpha());
    // A premultiplied half-transparent pixel reports its colour unscaled.
    let image = Image::from_bgra(1, 1, &[0, 0, 128, 128], true).unwrap();
    assert_eq!(image.single_color(), Some([255, 0, 0, 128]));
    assert!(image.has_alpha());
}

#[test]
fn drawing_an_image_records_it() {
    let frame = decoded_png();
    let image = Image::from_bgra(frame.width, frame.height, &frame.bgra, frame.premultiplied).unwrap();
    let mut recorder = Recorder::new(64.0, 64.0);
    recorder.draw_image(&image, Rect::new(0.0, 0.0, 32.0, 32.0), Rect::new(0.0, 0.0, 8.0, 8.0));
    recorder.draw_image(&image, Rect::new(32.0, 32.0, 16.0, 16.0), Rect::new(4.0, 4.0, 4.0, 4.0));
    drop(image);
    let list = recorder.take();
    assert_eq!(list.item_names(), ["draw-native-image", "draw-native-image"]);
    let second = list.item_text(1);
    assert!(second.contains("(source-rect at (4,4) size 4x4)"), "{second}");
    assert!(second.contains("(dest-rect at (32,32) size 16x16)"), "{second}");
    // The image is kept by reference: the dump names it only when asked for resource identifiers.
    assert!(!list.to_text(TextOptions::default()).contains("image-identifier"));
    assert!(list.to_text(TextOptions { resource_identifiers: true, ..TextOptions::default() }).contains("image-identifier"));
}
