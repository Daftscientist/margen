//! WebP: lossless, lossy and animated files, decoded by WebKit's WebP decoder over libwebp and its demuxer.

mod common;

use common::*;
use imgcodec::Repetition;
use std::time::Duration;

#[test]
fn lossless_webp_keeps_exact_pixels() {
    let mut decoder = straight_alpha_decoder("lossless-2x2.webp");
    assert_eq!(decoder.filename_extension(), "webp");
    assert_eq!(decoder.size(), Some((2, 2)));
    assert_eq!(decoder.frame_count(), 1);
    let frame = decoder.decode_frame(0).unwrap();
    // The file keeps the blue under the fully transparent pixel (it was written with `exact`), but WebKit blends each
    // decoded pixel onto a cleared canvas, as it does for every frame of an animation, and blending a pixel with alpha
    // 0 leaves the canvas as it was: that pixel comes back as all zeros even with straight alpha.
    assert_eq!(rgba_rows(&frame), vec![vec![(255, 0, 0, 255), (0, 255, 0, 128)], vec![(0, 0, 0, 0), (255, 255, 255, 255)]]);

    let premultiplied = common::decoder("lossless-2x2.webp").decode_frame(0).unwrap();
    assert_eq!(premultiplied.pixel(1, 0), bgra(0, 128, 0, 128));
    assert_eq!(premultiplied.pixel(0, 1), [0, 0, 0, 0]);
}

#[test]
fn lossy_webp_decodes_close_to_the_source() {
    let mut decoder = decoder("lossy-16x16.webp");
    assert_eq!(decoder.size(), Some((16, 16)));
    let frame = decoder.decode_frame(0).unwrap();
    // Lossy WebP stores YUV 4:2:0; a flat colour comes back within a few levels.
    for (x, y) in [(0, 0), (15, 0), (7, 8), (15, 15)] {
        assert_pixel_near(&frame, x, y, (40, 120, 200, 255), 4);
    }
}

#[test]
fn animated_webp_frames_durations_and_loop() {
    let mut decoder = decoder("animated-3.webp");
    assert_eq!(decoder.size(), Some((4, 4)));
    assert_eq!(decoder.frame_count(), 3);
    assert_eq!(decoder.repetition(), Repetition::Infinite);

    let frames: Vec<_> = (0..3).map(|i| decoder.decode_frame(i).unwrap_or_else(|| panic!("frame {i} decodes"))).collect();
    assert_pixel_near(&frames[0], 3, 3, (255, 0, 0, 255), 0);
    assert_pixel_near(&frames[1], 0, 0, (0, 255, 0, 255), 0);
    for y in 0..4 {
        for x in 0..4 {
            let expected = if x < 2 && y < 2 { (0, 0, 255, 255) } else { (0, 255, 0, 255) };
            assert_pixel_near(&frames[2], x, y, expected, 0);
        }
    }
    assert_eq!(decoder.frame_duration(0), Duration::from_millis(50));
    assert_eq!(decoder.frame_duration(1), Duration::from_millis(100), "10 ms is shown for 100 ms");
    assert_eq!(decoder.frame_duration(2), Duration::from_millis(200));
}
