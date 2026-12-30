// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Runs the `html-to-png` program itself: files in, a file out, problems on standard error.

use std::path::{Path, PathBuf};
use std::process::{Command, Output};

fn test_directory() -> PathBuf {
    PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("tests")
}

/// A new, empty directory for the files of the test `name`.
fn scratch_directory(name: &str) -> PathBuf {
    let directory = std::env::temp_dir().join(format!("html-to-png-cli-{}-{name}", std::process::id()));
    let _ = std::fs::remove_dir_all(&directory);
    std::fs::create_dir_all(&directory).expect("a scratch directory");
    directory
}

fn run(arguments: &[&Path]) -> Output {
    Command::new(env!("CARGO_BIN_EXE_html-to-png")).args(arguments).output().expect("the program starts")
}

fn standard_error(output: &Output) -> String {
    String::from_utf8_lossy(&output.stderr).into_owned()
}

/// The size and the pixels (blue, green, red, alpha) of a PNG file, decoded by the engine's own PNG decoder.
fn decode_png(bytes: &[u8]) -> (u32, u32, Vec<u8>) {
    let options = imgcodec::Options { premultiply_alpha: false, apply_color_profiles: false };
    let mut decoder = imgcodec::Decoder::with_options(bytes, true, options).expect("a PNG file");
    let frame = decoder.decode_frame(0).expect("the picture decodes");
    (frame.width, frame.height, frame.bgra)
}

#[test]
fn a_page_becomes_a_png_file() {
    let directory = scratch_directory("page");
    let picture = directory.join("boxes.png");
    let output = run(&[
        &test_directory().join("pages/boxes.html"),
        &picture,
        Path::new("--width"),
        Path::new("400"),
        Path::new("--height"),
        Path::new("220"),
        Path::new("--fonts"),
        &test_directory().join("fonts"),
    ]);
    assert!(output.status.success(), "{}", standard_error(&output));
    assert_eq!(standard_error(&output), "", "nothing to report for this page");
    // The same page, size and fonts as the reference picture, so the same pixels. Pixels are compared, not the
    // bytes of the files: two PNG files of one picture need not be the same bytes.
    let written = decode_png(&std::fs::read(&picture).expect("the picture was written"));
    let reference = decode_png(&std::fs::read(test_directory().join("reference/boxes.png")).expect("the reference"));
    assert_eq!((written.0, written.1), (400, 220), "the size of the picture written");
    assert!(written == reference, "the picture written is not the reference picture");
}

/// A directory with the Ahem test font alone: every letter is a solid square, so text in it is easy to recognise.
#[test]
fn fonts_draws_text_with_the_fonts_of_the_directory() {
    let directory = scratch_directory("fonts");
    std::fs::create_dir_all(directory.join("fonts/below")).expect("a font directory");
    std::fs::copy(test_directory().join("fonts/Ahem.ttf"), directory.join("fonts/below/Ahem.ttf")).expect("the font");
    let page = directory.join("page.html");
    // The page asks for no particular font: it gets the bundled sans-serif, or Ahem when that is the only font there is.
    std::fs::write(&page, "<!DOCTYPE html><body style='margin: 0; font: 20px/20px sans-serif; color: rgb(0, 0, 255)'>XX").expect("the page");
    let draw = |name: &str, more: &[&Path]| {
        let picture = directory.join(name);
        let mut arguments = vec![page.as_path(), &picture, Path::new("--width"), Path::new("60"), Path::new("--height"), Path::new("30")];
        arguments.extend(more);
        let output = run(&arguments);
        assert!(output.status.success(), "{}", standard_error(&output));
        assert_eq!(standard_error(&output), "");
        let (width, height, pixels) = decode_png(&std::fs::read(&picture).expect("the picture was written"));
        assert_eq!((width, height), (60, 30));
        pixels
    };

    let with_ahem = draw("ahem.png", &[Path::new("--fonts"), &directory.join("fonts")]);
    for (at, pixel) in with_ahem.chunks(4).enumerate() {
        let (x, y) = (at % 60, at / 60);
        let expected = if x < 40 && y < 20 { [255, 0, 0, 255] } else { [255, 255, 255, 255] };
        assert_eq!(pixel, expected, "the blue, green, red and alpha of the pixel ({x}, {y})");
    }
    // Without --fonts the same page has two letters with white between their strokes.
    let with_the_bundled_fonts = draw("bundled.png", &[]);
    let white = (0..20).flat_map(|y| (0..40).map(move |x| (y * 60 + x) * 4)).filter(|&at| with_the_bundled_fonts[at..at + 4] == [255; 4]).count();
    assert!((200..800).contains(&white), "{white} of the 800 pixels under the letters are white");
}

#[test]
fn a_directory_without_fonts_is_an_error() {
    let directory = scratch_directory("no-fonts");
    std::fs::write(directory.join("notes.txt"), "not a font").expect("a file");
    let page = directory.join("page.html");
    let picture = directory.join("page.png");
    std::fs::write(&page, "<!DOCTYPE html><p>text</p>").expect("the page");
    let output = run(&[&page, &picture, Path::new("--fonts"), &directory]);
    assert_eq!(output.status.code(), Some(1));
    assert!(standard_error(&output).contains("no font files"), "{}", standard_error(&output));

    let output = run(&[&page, &picture, Path::new("--fonts"), &directory.join("missing")]);
    assert_eq!(output.status.code(), Some(1));
    assert!(standard_error(&output).contains("missing: "), "{}", standard_error(&output));
    assert!(!picture.exists(), "no picture is written without the fonts asked for");
}

#[test]
fn what_is_not_painted_is_reported_and_the_picture_is_still_written() {
    let directory = scratch_directory("notes");
    let page = directory.join("page.html");
    let picture = directory.join("page.png");
    std::fs::write(&page, "<!DOCTYPE html><div style='height: 20px; background: teal; box-shadow: 0 0 4px black'></div>").expect("the page");
    let output = run(&[&page, &picture, Path::new("--width"), Path::new("100"), Path::new("--height"), Path::new("50"), Path::new("--scale"), Path::new("2"), Path::new("--transparent")]);
    assert!(output.status.success(), "{}", standard_error(&output));
    assert_eq!(standard_error(&output), "html-to-png: not painted yet: `box-shadow` on <div>\n");
    let written = std::fs::read(&picture).expect("the picture was written");
    // A PNG file of 200 x 100 pixels: the signature, then the header's width and height.
    assert_eq!(written[..8], [0x89, b'P', b'N', b'G', 0x0d, 0x0a, 0x1a, 0x0a]);
    assert_eq!(written[16..24], [0, 0, 0, 200, 0, 0, 0, 100]);
}

#[test]
fn a_page_that_cannot_be_rendered_fails_with_the_reason() {
    let directory = scratch_directory("failure");
    let page = directory.join("page.html");
    let picture = directory.join("page.png");
    // Flex layout is not built in `boxlayout` yet (tables were the example here until it laid them out).
    std::fs::write(&page, "<!DOCTYPE html><div style='display: flex'><p>item</p></div>").expect("the page");
    let output = run(&[&page, &picture]);
    assert_eq!(output.status.code(), Some(1));
    assert!(standard_error(&output).starts_with("html-to-png: the page could not be laid out: "), "{}", standard_error(&output));
    assert!(!picture.exists(), "no picture is written for a page that failed");

    let output = run(&[&directory.join("missing.html"), &picture]);
    assert_eq!(output.status.code(), Some(1));
    assert!(standard_error(&output).contains("missing.html"), "{}", standard_error(&output));
}

#[test]
fn wrong_arguments_print_the_usage() {
    for arguments in [&[][..], &[Path::new("only-one.html")][..], &[Path::new("a.html"), Path::new("b.png"), Path::new("--depth"), Path::new("3")][..], &[Path::new("a.html"), Path::new("b.png"), Path::new("--width")][..]] {
        let output = run(arguments);
        assert_eq!(output.status.code(), Some(2), "{arguments:?}");
        assert!(standard_error(&output).contains("usage: html-to-png [options] <page.html> <picture.png>"), "{}", standard_error(&output));
    }
}
