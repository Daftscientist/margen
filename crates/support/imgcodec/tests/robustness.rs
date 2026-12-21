//! Bad input: too short, unknown, truncated, corrupt or empty data never crashes; it gives no decoder, an error
//! status, or no frame.

mod common;

use common::*;
use imgcodec::{probe, Decoder, Options, Status};

#[test]
fn too_short_or_unknown_data_has_no_decoder() {
    assert!(Decoder::new(&[]).is_none());
    // Every signature is recognised from 14 bytes (the WebP one is the longest); a whole PNG signature is not enough.
    assert!(Decoder::new(&sample("rgba-2x2.png")[..13]).is_none());
    assert!(Decoder::new(b"<svg xmlns='http://www.w3.org/2000/svg'/>").is_none());
    assert!(Decoder::new(&[0u8; 64]).is_none());
    assert_eq!(probe(b"plain text, not an image"), None);
}

#[test]
fn each_signature_picks_its_decoder() {
    for (name, extension) in [
        ("rgba-2x2.png", "png"),
        ("baseline-16x8.jpg", "jpg"),
        ("animated-3.gif", "gif"),
        ("lossy-16x16.webp", "webp"),
        ("rgba32-2x2.bmp", "bmp"),
        ("two-sizes.ico", "ico"),
        ("hotspot.cur", "ico"),
    ] {
        let bytes = sample(name);
        let decoder = Decoder::with_options(&bytes[..14], false, Options::default()).unwrap_or_else(|| panic!("{name}: signature not recognised"));
        assert_eq!(decoder.filename_extension(), extension, "{name}");
    }
}

#[test]
fn truncated_still_images_have_no_complete_frame() {
    // Three quarters of each file (the header and part of the pixel data), given as all the data there will be: no
    // frame is complete, and whatever is shown is a whole buffer of the image's size.
    for name in ["rgba-2x2.png", "baseline-16x8.jpg", "lossless-2x2.webp", "rgb24-3x2.bmp"] {
        let bytes = sample(name);
        let mut decoder = Decoder::new(&bytes[..bytes.len() * 3 / 4]).unwrap_or_else(|| panic!("{name}: signature not recognised"));
        if let Some(frame) = decoder.decode_frame(0) {
            assert_eq!(frame.bgra.len(), (frame.width * frame.height * 4) as usize, "{name}");
        }
        assert!(!decoder.frame_is_complete(0), "{name}: a truncated file has no complete frame");
    }
}

#[test]
fn truncated_animations_and_icons_decode_what_is_there() {
    for name in ["animated-3.gif", "animated-3.webp", "two-sizes.ico"] {
        let bytes = sample(name);
        let mut decoder = Decoder::new(&bytes[..bytes.len() * 2 / 3]).unwrap_or_else(|| panic!("{name}: signature not recognised"));
        let count = decoder.frame_count();
        assert!(count <= 3, "{name}: {count} frames");
        for index in 0..count {
            if let Some(frame) = decoder.decode_frame(index) {
                assert_eq!(frame.bgra.len(), (frame.width * frame.height * 4) as usize, "{name}");
            }
        }
    }
}

#[test]
fn corrupt_data_after_a_valid_signature_is_an_error() {
    // A PNG signature followed by garbage instead of an IHDR chunk.
    let mut png = sample("rgba-2x2.png")[..8].to_vec();
    png.extend(std::iter::repeat(0xA5).take(64));
    let mut decoder = Decoder::new(&png).expect("the signature is a PNG's");
    assert_eq!(decoder.size(), None);
    assert_eq!(decoder.decode_frame(0), None);
    assert_eq!(decoder.status(), Status::Error);

    // A GIF whose image data is cut off and replaced by garbage.
    let mut gif = sample("animated-3.gif")[..60].to_vec();
    gif.extend(std::iter::repeat(0xFF).take(64));
    let mut decoder = Decoder::new(&gif).expect("the signature is a GIF's");
    let count = decoder.frame_count();
    for index in 0..count.max(1) {
        let _ = decoder.decode_frame(index);
    }
}

#[test]
fn zero_size_images_have_no_frame() {
    // A PNG whose IHDR says 0x0 pixels.
    let mut png = sample("rgba-2x2.png");
    png[16..24].copy_from_slice(&[0; 8]);
    let mut decoder = Decoder::new(&png).expect("the signature is a PNG's");
    assert_eq!(decoder.size(), None);
    assert_eq!(decoder.decode_frame(0), None);
}

#[test]
fn decoders_move_between_threads() {
    let bytes = sample("animated-3.gif");
    let handles: Vec<_> = (0..4)
        .map(|_| {
            let mut decoder = Decoder::new(&bytes).unwrap();
            std::thread::spawn(move || (0..3).map(|i| decoder.decode_frame(i).unwrap().pixel(0, 0)).collect::<Vec<_>>())
        })
        .collect();
    for handle in handles {
        assert_eq!(handle.join().unwrap(), vec![bgra(255, 0, 0, 255), bgra(0, 255, 0, 255), bgra(0, 0, 255, 255)]);
    }
}
