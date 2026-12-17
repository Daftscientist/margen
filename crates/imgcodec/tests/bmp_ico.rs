//! BMP, ICO and CUR, decoded by WebKit's own BMP and icon readers (no library); an ICO entry may hold a PNG, which
//! goes to the PNG decoder.

mod common;

use common::*;

#[test]
fn bmp_24_bit_rows_with_padding() {
    let mut decoder = decoder("rgb24-3x2.bmp");
    assert_eq!(decoder.filename_extension(), "bmp");
    assert_eq!(decoder.size(), Some((3, 2)));
    let frame = decoder.decode_frame(0).unwrap();
    assert_eq!(
        rgba_rows(&frame),
        vec![vec![(255, 0, 0, 255), (0, 255, 0, 255), (0, 0, 255, 255)], vec![(10, 20, 30, 255), (40, 50, 60, 255), (70, 80, 90, 255)]]
    );
    assert!(!decoder.frame_has_alpha(0));
}

#[test]
fn bmp_32_bit_with_alpha() {
    let mut decoder = straight_alpha_decoder("rgba32-2x2.bmp");
    let frame = decoder.decode_frame(0).unwrap();
    assert_eq!(rgba_rows(&frame), vec![vec![(255, 0, 0, 255), (0, 255, 0, 128)], vec![(0, 0, 255, 64), (255, 255, 255, 255)]]);
    assert!(decoder.frame_has_alpha(0));
}

#[test]
fn ico_with_a_bmp_and_a_png_entry() {
    let mut decoder = straight_alpha_decoder("two-sizes.ico");
    assert_eq!(decoder.filename_extension(), "ico");
    // Entries are ordered largest first; the image's size is the largest entry's.
    assert_eq!(decoder.frame_count(), 2);
    assert_eq!(decoder.size(), Some((4, 4)));
    assert_eq!(decoder.frame_size(0), (4, 4));
    assert_eq!(decoder.frame_size(1), (2, 2));
    assert_eq!(decoder.hot_spot(), None, "an icon has no hot spot");

    // The 4x4 entry is a PNG.
    let png = decoder.decode_frame(0).unwrap();
    assert_eq!((png.width, png.height), (4, 4));
    assert!(rgba_rows(&png).iter().flatten().all(|&p| p == (0, 0, 255, 255)));

    // The 2x2 entry is a 32-bit bitmap. Its first stored pixel (bottom left) has alpha 0; the reader treats leading
    // zero alpha as "no alpha channel" until it meets a non-zero one, then clears what it drew, so that pixel ends up
    // fully transparent, not blue.
    let bmp = decoder.decode_frame(1).unwrap();
    assert_eq!((bmp.width, bmp.height), (2, 2));
    assert_eq!(rgba_rows(&bmp), vec![vec![(255, 0, 0, 255), (0, 255, 0, 128)], vec![(0, 0, 0, 0), (255, 255, 255, 255)]]);
}

#[test]
fn cursor_hot_spot() {
    let mut decoder = decoder("hotspot.cur");
    assert_eq!(decoder.filename_extension(), "ico");
    assert_eq!(decoder.size(), Some((2, 2)));
    assert_eq!(decoder.hot_spot(), Some((1, 0)));
    let frame = decoder.decode_frame(0).unwrap();
    assert_eq!(frame.pixel(0, 0), bgra(255, 0, 0, 255));
}
