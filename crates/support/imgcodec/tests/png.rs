//! PNG: 8-bit RGBA, Adam7 interlacing and 16-bit samples, decoded by WebKit's PNG decoder over libpng.

mod common;

use common::*;
use imgcodec::{Decoder, Frame, Orientation, Repetition, Status};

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

/// The pixels of the whole interlaced picture, and which of them differ from it in `frame`.
fn differing_pixels(frame: &Frame, whole: &Frame) -> usize {
    assert_eq!((frame.width, frame.height, frame.bgra.len()), (whole.width, whole.height, whole.bgra.len()));
    frame.bgra.chunks(4).zip(whole.bgra.chunks(4)).filter(|(a, b)| a != b).count()
}

#[test]
fn an_interlaced_png_that_ends_early_shows_the_passes_it_has() {
    let bytes = sample("interlaced-8x8.png");
    let whole = decoder("interlaced-8x8.png").decode_frame(0).unwrap();
    let mut shown = 0;
    let mut fewest_differing = 64;
    for length in 14..bytes.len() {
        let mut decoder = Decoder::new(&bytes[..length]).expect("the signature is there");
        let Some(frame) = decoder.decode_frame(0) else {
            assert_eq!(shown, 0, "{length} bytes show nothing, and fewer bytes show something");
            assert_eq!(decoder.status(), Status::Error, "{length} bytes: nothing to show is an error");
            continue;
        };
        shown += 1;
        assert_eq!(decoder.status(), Status::Complete, "{length} bytes: all the data has arrived");
        // The end of the file is not needed to have every pixel, but the frame is complete only with it.
        assert!(!decoder.frame_is_complete(0), "{length} bytes: the frame is not complete");
        // The first pixel of the first pass is there from the start, and passes only add pixels.
        assert_eq!(frame.pixel(0, 0), whole.pixel(0, 0), "{length} bytes");
        let differing = differing_pixels(&frame, &whole);
        assert!(differing <= fewest_differing, "{length} bytes: {differing} pixels differ, after {fewest_differing}");
        fewest_differing = differing;
        // Asking again gives the same picture.
        assert_eq!(decoder.decode_frame(0), Some(frame), "{length} bytes");
    }
    assert!(shown > 20, "only {shown} of the shortened files show something");
    assert_eq!(fewest_differing, 0, "a file without its last chunk has every pixel");
}

#[test]
fn a_png_that_ends_before_its_first_row_has_no_frame() {
    let bytes = sample("interlaced-8x8.png");
    // Up to the length and the type of the image data.
    let mut decoder = Decoder::new(&bytes[..8 + 25 + 8]).unwrap();
    assert_eq!(decoder.decode_frame(0), None);
    assert_eq!(decoder.status(), Status::Error);
}

/// The file with another chunk before its image data.
fn with_chunk(file: &[u8], kind: &[u8; 4], data: &[u8]) -> Vec<u8> {
    let checksum = !kind.iter().chain(data).fold(!0u32, |crc, &byte| {
        (0..8).fold(crc ^ u32::from(byte), |crc, _| if crc & 1 == 1 { crc >> 1 ^ 0xEDB8_8320 } else { crc >> 1 })
    });
    let header_end = 8 + 25;
    let mut out = file[..header_end].to_vec();
    out.extend((data.len() as u32).to_be_bytes());
    out.extend(kind);
    out.extend(data);
    out.extend(checksum.to_be_bytes());
    out.extend(&file[header_end..]);
    out
}

#[test]
fn a_chunk_with_an_invalid_type_is_ignored_when_the_image_does_not_need_it() {
    let whole = decoder("interlaced-8x8.png").decode_frame(0).unwrap();
    // A small first letter says that the chunk is not needed.
    let file = with_chunk(&sample("interlaced-8x8.png"), b"s\x01IT", &[4, 4, 4]);
    let mut decoder = Decoder::new(&file).unwrap();
    assert_eq!(decoder.decode_frame(0).as_ref(), Some(&whole));

    // The same when the file arrives in pieces, wherever they end.
    for first in 14..file.len() {
        let mut decoder = Decoder::with_options(&file[..first], false, Default::default()).unwrap();
        let _ = decoder.decode_frame(0);
        decoder.set_data(&file[..(first + 5).min(file.len())], false);
        let _ = decoder.decode_frame(0);
        decoder.set_data(&file, true);
        assert_eq!(decoder.decode_frame(0).as_ref(), Some(&whole), "first piece of {first} bytes");
        assert!(decoder.frame_is_complete(0));
    }

    // A chunk whose length reaches past the end of the file leaves nothing to show.
    let mut cut = file.clone();
    cut[33..37].copy_from_slice(&0x7FFF_FFFFu32.to_be_bytes());
    assert_eq!(Decoder::new(&cut).unwrap().decode_frame(0), None);

    // An image cannot be shown without a chunk whose type starts with a capital letter.
    let file = with_chunk(&sample("interlaced-8x8.png"), b"S\x01IT", &[4, 4, 4]);
    assert_eq!(Decoder::new(&file).unwrap().decode_frame(0), None);
}

#[test]
fn a_cicp_chunk_names_the_colour_space() {
    let file = sample("rgba-2x2.png");
    let plain = decoder("rgba-2x2.png").decode_frame(0).unwrap();
    // sRGB: the pixels stay as they are.
    let srgb = Decoder::new(&with_chunk(&file, b"cICP", &[1, 13, 0, 1])).unwrap().decode_frame(0).unwrap();
    for (converted, original) in srgb.bgra.iter().zip(&plain.bgra) {
        assert!(converted.abs_diff(*original) <= 1, "{srgb:?}");
    }
    // BT.2020 in linear light: white stays white.
    let bt2020 = Decoder::new(&with_chunk(&file, b"cICP", &[9, 8, 0, 1])).unwrap().decode_frame(0).unwrap();
    assert_pixel_near(&bt2020, 1, 1, (255, 255, 255, 255), 1);
    // High dynamic range is not converted, and a chunk of the wrong size is ignored.
    for data in [&[9, 16, 0, 1][..], &[12, 13, 0][..]] {
        let frame = Decoder::new(&with_chunk(&file, b"cICP", data)).unwrap().decode_frame(0).unwrap();
        assert_eq!(frame, plain, "{data:?}");
    }

    // Display P3 has more saturated colours than sRGB: a middle blue-grey moves away from grey.
    let picture = sample("interlaced-8x8.png");
    let original = decoder("interlaced-8x8.png").decode_frame(0).unwrap();
    let p3 = Decoder::new(&with_chunk(&picture, b"cICP", &[12, 13, 0, 1])).unwrap().decode_frame(0).unwrap();
    let ([_, green, red, _], [_, p3_green, p3_red, _]) = (original.pixel(2, 5), p3.pixel(2, 5));
    assert!(p3_red < red && p3_green >= green, "red {red} became {p3_red}, green {green} became {p3_green}");
}
