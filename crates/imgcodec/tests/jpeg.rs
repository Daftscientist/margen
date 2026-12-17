//! JPEG: baseline and progressive files and the EXIF orientation, decoded by WebKit's JPEG decoder over libjpeg.
//! JPEG is lossy, so pixels are compared within a small tolerance; the samples are flat 8x8 blocks at quality 100
//! without chroma subsampling, where the only error is the colour conversion's rounding.

mod common;

use common::*;
use imgcodec::{Orientation, Repetition};

const LEFT: (u8, u8, u8, u8) = (200, 40, 40, 255);
const RIGHT: (u8, u8, u8, u8) = (30, 90, 220, 255);

fn check_blocks(name: &str) {
    let mut decoder = decoder(name);
    assert_eq!(decoder.filename_extension(), "jpg");
    assert_eq!(decoder.size(), Some((16, 8)));
    assert_eq!(decoder.frame_count(), 1);
    assert_eq!(decoder.repetition(), Repetition::None);
    let frame = decoder.decode_frame(0).expect("the frame decodes");
    assert_eq!((frame.width, frame.height), (16, 8));
    for y in 0..8 {
        for x in 0..16 {
            assert_pixel_near(&frame, x, y, if x < 8 { LEFT } else { RIGHT }, 3);
        }
    }
    assert!(decoder.frame_is_complete(0));
    assert!(!decoder.frame_has_alpha(0), "JPEG has no alpha");
}

#[test]
fn baseline_jpeg_decodes() {
    check_blocks("baseline-16x8.jpg");
    assert_eq!(decoder("baseline-16x8.jpg").frame_orientation(0), Orientation::TopLeft);
}

#[test]
fn progressive_jpeg_decodes() {
    check_blocks("progressive-16x8.jpg");
}

#[test]
fn exif_orientation_is_reported_and_pixels_stay_as_stored() {
    let mut decoder = decoder("orientation6-16x8.jpg");
    // Orientation 6: the picture must be turned 90 degrees clockwise. The decoder reports it and leaves the pixels
    // (and the size) as stored; turning them is the drawing code's job.
    let frame = decoder.decode_frame(0).unwrap();
    assert_eq!(decoder.frame_orientation(0), Orientation::RightTop);
    assert_eq!(decoder.frame_orientation(0).exif_value(), 6);
    assert_eq!(decoder.size(), Some((16, 8)));
    assert_pixel_near(&frame, 0, 0, LEFT, 3);
    assert_pixel_near(&frame, 15, 7, RIGHT, 3);
}
