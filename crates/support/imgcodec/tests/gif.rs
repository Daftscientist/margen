//! GIF: an animation of three frames, decoded by WebKit's own GIF reader (no library).

mod common;

use common::*;
use imgcodec::Repetition;
use std::time::Duration;

#[test]
fn animated_gif_frames_durations_and_loop_count() {
    let mut decoder = decoder("animated-3.gif");
    assert_eq!(decoder.filename_extension(), "gif");
    assert_eq!(decoder.size(), Some((4, 4)));
    assert_eq!(decoder.frame_count(), 3);
    // The file's loop extension says to repeat twice, so the animation plays three times.
    assert_eq!(decoder.repetition(), Repetition::Count(3));

    let frames: Vec<_> = (0..3).map(|i| decoder.decode_frame(i).unwrap_or_else(|| panic!("frame {i} decodes"))).collect();
    for frame in &frames {
        assert_eq!((frame.width, frame.height), (4, 4), "every frame is the whole picture");
    }
    // Frame 0 is red, frame 1 green.
    assert!(rgba_rows(&frames[0]).iter().flatten().all(|&p| p == (255, 0, 0, 255)));
    assert!(rgba_rows(&frames[1]).iter().flatten().all(|&p| p == (0, 255, 0, 255)));
    // Frame 2 stores only a 2x2 blue square at the top left; the rest is frame 1 underneath.
    for y in 0..4 {
        for x in 0..4 {
            let expected = if x < 2 && y < 2 { (0, 0, 255, 255) } else { (0, 255, 0, 255) };
            assert_pixel_near(&frames[2], x, y, expected, 0);
        }
    }

    // Durations are known once a frame is decoded: 50 ms, 0 ms (shown for 100 ms, as in other browsers), 200 ms.
    assert!((0..3).all(|i| decoder.frame_is_complete(i)));
    assert_eq!(decoder.frame_duration(0), Duration::from_millis(50));
    assert_eq!(decoder.frame_duration(1), Duration::from_millis(100));
    assert_eq!(decoder.frame_duration(2), Duration::from_millis(200));
}

#[test]
fn a_frame_not_decoded_yet_has_no_duration() {
    let decoder = decoder("animated-3.gif");
    assert_eq!(decoder.frame_count(), 3);
    assert!(!decoder.frame_is_complete(2));
    assert_eq!(decoder.frame_duration(2), Duration::ZERO);
}
