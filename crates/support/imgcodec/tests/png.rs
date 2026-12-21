//! PNG: 8-bit RGBA, Adam7 interlacing and 16-bit samples, decoded by WebKit's PNG decoder over libpng.

mod common;

use common::*;
use imgcodec::{Orientation, Repetition, Status};

#[test]
fn rgba_png_decodes_to_exact_pixels() {
    let mut decoder = straight_alpha_decoder("rgba-2x2.png");
    assert_eq!(decoder.status(), Status::Complete);
    assert_eq!(decoder.filename_extension(), "png");
    assert_eq!(decoder.size(), Some((2, 2)));
    assert_eq!(decoder.frame_count(), 1);
    assert_eq!(decoder.repetition(), Repetition::None);
    assert_eq!(decoder.hot_spot(), None);
    assert_eq!(decoder.frame_orientation(0), Orientation::TopLeft);

    let frame = decoder.decode_frame(0).expect("the frame decodes");
    assert_eq!((frame.width, frame.height, frame.premultiplied), (2, 2, false));
    assert_eq!(frame.bgra.len(), 2 * 2 * 4);
    assert_eq!(rgba_rows(&frame), vec![vec![(255, 0, 0, 255), (0, 255, 0, 128)], vec![(0, 0, 255, 0), (255, 255, 255, 255)]]);
    assert!(decoder.frame_is_complete(0));
    assert!(decoder.frame_has_alpha(0));
}

#[test]
fn premultiplied_alpha_is_the_default() {
    let mut decoder = decoder("rgba-2x2.png");
    let frame = decoder.decode_frame(0).unwrap();
    assert!(frame.premultiplied);
    // 255 * 128 / 255 = 128 for the half-transparent green; the fully transparent blue becomes all zeros.
    assert_eq!(frame.pixel(0, 0), bgra(255, 0, 0, 255));
    assert_eq!(frame.pixel(1, 0), bgra(0, 128, 0, 128));
    assert_eq!(frame.pixel(0, 1), [0, 0, 0, 0]);
    assert_eq!(frame.pixel(1, 1), bgra(255, 255, 255, 255));
}

#[test]
fn interlaced_png_is_deinterlaced() {
    let mut decoder = decoder("interlaced-8x8.png");
    assert_eq!(decoder.size(), Some((8, 8)));
    let frame = decoder.decode_frame(0).unwrap();
    for y in 0..8u32 {
        for x in 0..8u32 {
            let expected = ((x * 32) as u8, (y * 32) as u8, (255 - (x + y) * 16) as u8, 255);
            assert_pixel_near(&frame, x, y, expected, 0);
        }
    }
    assert!(!decoder.frame_has_alpha(0), "an RGB PNG is opaque");
}

#[test]
fn sixteen_bit_samples_become_eight_bit() {
    let mut decoder = straight_alpha_decoder("rgba16-3x2.png");
    assert_eq!(decoder.size(), Some((3, 2)));
    let frame = decoder.decode_frame(0).unwrap();
    assert_eq!(
        rgba_rows(&frame),
        vec![vec![(0, 255, 7, 255), (100, 155, 7, 255), (200, 55, 7, 255)], vec![(10, 20, 30, 51); 3]]
    );

    // Premultiplied: 10 * 51 / 255 = 2, 20 * 51 / 255 = 4, 30 * 51 / 255 = 6.
    let premultiplied = common::decoder("rgba16-3x2.png").decode_frame(0).unwrap();
    assert_eq!(premultiplied.pixel(2, 1), bgra(2, 4, 6, 51));
}
