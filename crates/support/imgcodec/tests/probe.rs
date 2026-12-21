//! Reading an image's size from its first bytes, and decoding data that arrives in pieces, as it does from the
//! network: the size is known once the header is in, long before the pixels.

mod common;

use common::*;
use imgcodec::{probe, Decoder, Info, Options, Status};

#[test]
fn probe_reads_the_size_of_every_format() {
    for (name, extension, width, height) in [
        ("rgba-2x2.png", "png", 2, 2),
        ("baseline-16x8.jpg", "jpg", 16, 8),
        ("animated-3.gif", "gif", 4, 4),
        ("lossless-2x2.webp", "webp", 2, 2),
        ("animated-3.webp", "webp", 4, 4),
        ("rgb24-3x2.bmp", "bmp", 3, 2),
        ("two-sizes.ico", "ico", 4, 4),
    ] {
        assert_eq!(probe(&sample(name)), Some(Info { extension: extension.into(), width, height }), "{name}");
    }
}

#[test]
fn png_size_is_known_from_the_header_alone() {
    let png = sample("interlaced-8x8.png");
    // The 8-byte signature and the IHDR chunk (4 length + 4 type + 13 data + 4 CRC) are the first 33 bytes. libpng
    // hands the header over when it reaches the next chunk, here the first IDAT, whose length and type are 8 more.
    assert_eq!(&png[37..41], b"IDAT");
    assert_eq!(probe(&png[..40]), None, "the IDAT chunk's type has not fully arrived");
    let header = &png[..41];
    assert_eq!(probe(header), Some(Info { extension: "png".into(), width: 8, height: 8 }));

    let mut decoder = Decoder::with_options(header, false, Options::default()).unwrap();
    assert_eq!(decoder.status(), Status::SizeAvailable);
    assert_eq!(decoder.size(), Some((8, 8)));
    assert_eq!(decoder.decode_frame(0), None, "no pixel data has arrived");

    decoder.set_data(&png, true);
    assert_eq!(decoder.status(), Status::Complete);
    let frame = decoder.decode_frame(0).unwrap();
    assert_pixel_near(&frame, 7, 7, (224, 224, 31, 255), 0);
}

#[test]
fn status_progresses_as_data_arrives() {
    let gif = sample("animated-3.gif");
    // The GIF header and logical screen descriptor are 13 bytes; the decoder needs 14 to recognise any signature.
    let mut decoder = Decoder::with_options(&gif[..14], false, Options::default()).expect("GIF89a is recognised");
    assert!(decoder.status() >= Status::TypeAvailable);
    assert_eq!(decoder.filename_extension(), "gif");

    decoder.set_data(&gif[..gif.len() / 2], false);
    assert_eq!(decoder.status(), Status::SizeAvailable);
    assert_eq!(decoder.size(), Some((4, 4)));

    decoder.set_data(&gif, true);
    assert_eq!(decoder.status(), Status::Complete);
    assert_eq!(decoder.frame_count(), 3);
}

#[test]
fn a_jpeg_cut_short_decodes_what_has_arrived() {
    let jpeg = sample("progressive-16x8.jpg");
    let mut decoder = Decoder::with_options(&jpeg[..jpeg.len() - 40], false, Options::default()).unwrap();
    assert_eq!(decoder.size(), Some((16, 8)));
    // Whatever a partial decode shows, it is never complete before all the data is in.
    if let Some(frame) = decoder.decode_frame(0) {
        assert_eq!((frame.width, frame.height), (16, 8));
    }
    assert!(!decoder.frame_is_complete(0));

    decoder.set_data(&jpeg, true);
    let frame = decoder.decode_frame(0).unwrap();
    assert!(decoder.frame_is_complete(0));
    assert_pixel_near(&frame, 0, 0, (200, 40, 40, 255), 3);
}
