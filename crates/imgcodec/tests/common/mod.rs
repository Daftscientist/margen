//! Helpers the decoder tests share: reading the sample images and comparing pixels.
#![allow(dead_code)]

use imgcodec::{Decoder, Frame, Options};
use std::path::PathBuf;

/// The bytes of a sample image under tests/data (written by tests/data/make-samples.py).
pub fn sample(name: &str) -> Vec<u8> {
    let path = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("tests/data").join(name);
    std::fs::read(&path).unwrap_or_else(|e| panic!("{}: {e}", path.display()))
}

/// A decoder for a whole sample file.
pub fn decoder(name: &str) -> Decoder {
    Decoder::new(&sample(name)).unwrap_or_else(|| panic!("{name}: no decoder recognises the file"))
}

/// A decoder for a whole sample file that keeps alpha unpremultiplied, so pixels are exactly the file's.
pub fn straight_alpha_decoder(name: &str) -> Decoder {
    let options = Options { premultiply_alpha: false, ..Options::default() };
    Decoder::with_options(&sample(name), true, options).unwrap_or_else(|| panic!("{name}: no decoder recognises the file"))
}

/// The bytes of a pixel with these components, in a frame's order (blue, green, red, alpha).
pub fn bgra(red: u8, green: u8, blue: u8, alpha: u8) -> [u8; 4] {
    [blue, green, red, alpha]
}

/// Every pixel of the frame, row by row, as (red, green, blue, alpha).
pub fn rgba_rows(frame: &Frame) -> Vec<Vec<(u8, u8, u8, u8)>> {
    (0..frame.height)
        .map(|y| {
            (0..frame.width)
                .map(|x| {
                    let [b, g, r, a] = frame.pixel(x, y);
                    (r, g, b, a)
                })
                .collect()
        })
        .collect()
}

/// Asserts that the pixel at (x, y) is within `tolerance` of (red, green, blue, alpha) in every component.
pub fn assert_pixel_near(frame: &Frame, x: u32, y: u32, expected: (u8, u8, u8, u8), tolerance: u8) {
    let [b, g, r, a] = frame.pixel(x, y);
    let actual = (r, g, b, a);
    let near = |p: u8, q: u8| p.abs_diff(q) <= tolerance;
    assert!(
        near(r, expected.0) && near(g, expected.1) && near(b, expected.2) && near(a, expected.3),
        "pixel ({x}, {y}) is {actual:?}, expected {expected:?} within {tolerance}"
    );
}
