// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Renders the pages in `tests/pages` and compares each picture with its reference in `tests/reference`.
//!
//! The references were made by this example, so on their own they only show that the output has not changed. What
//! makes them trustworthy is in the tests: for the pages set in the Ahem test font, whose glyphs are solid squares,
//! each test also checks pixels whose colour follows from the page's CSS by arithmetic. A reference that agrees with
//! those checks was right when it was made.
//!
//! When a test of a page fails, for a wrong pixel or a difference from the reference, it prints the picture it
//! painted as a PNG file in hexadecimal, since the remote builder (`scripts/margen-build`) only sends logs back.
//! To look at it, or to accept it as the new reference:
//!
//! ```sh
//! grep '^PNG text ' .margen-build/html-to-png.test.log | cut -d' ' -f3 | xxd -r -p > examples/html-to-png/tests/reference/text.png
//! ```
//!
//! On a machine that builds the crates itself, `HTML_TO_PNG_WRITE_REFERENCES=1 cargo test -p html-to-png` writes the
//! files directly. Look at a picture before accepting it.

use html_to_png::{Options, Picture};
use std::path::PathBuf;
use std::sync::Once;

const WHITE: [u8; 4] = [255, 255, 255, 255];
/// A viewport that every page of `tests/pages` fits in.
const WIDTH: u32 = 400;

fn test_directory() -> PathBuf {
    PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("tests")
}

/// Makes the fonts of `tests/fonts` the only fonts, so that the pictures do not depend on the machine.
fn use_test_fonts() {
    static FONTS: Once = Once::new();
    FONTS.call_once(|| html_to_png::use_fonts_from(&test_directory().join("fonts")).expect("set up the test fonts"));
}

/// The markup of `tests/pages/<name>.html`.
fn page(name: &str) -> String {
    let page = test_directory().join("pages").join(format!("{name}.html"));
    std::fs::read_to_string(&page).unwrap_or_else(|error| panic!("{}: {error}", page.display()))
}

/// The picture of a page of `tests/pages`. If the test that holds it fails, the picture is printed (see the top of
/// this file).
struct Rendered {
    name: &'static str,
    picture: Picture,
}

impl std::ops::Deref for Rendered {
    type Target = Picture;

    fn deref(&self) -> &Picture {
        &self.picture
    }
}

impl Drop for Rendered {
    fn drop(&mut self) {
        if std::thread::panicking() {
            let hex: String = self.picture.to_png().iter().map(|byte| format!("{byte:02x}")).collect();
            for line in hex.as_bytes().chunks(120) {
                eprintln!("PNG {} {}", self.name, String::from_utf8_lossy(line));
            }
            eprintln!("{}: the picture that was painted is printed above as a PNG file in hexadecimal; see the top of tests/pages.rs", self.name);
        }
    }
}

/// Renders `tests/pages/<name>.html` in a viewport of 400 x `height` CSS pixels with the test fonts.
fn render(name: &'static str, height: u32) -> Rendered {
    use_test_fonts();
    let picture = html_to_png::render(&page(name), &Options { width: WIDTH, height, ..Options::default() }).unwrap_or_else(|error| panic!("{name}: {error}"));
    assert_eq!(picture.not_painted, [""; 0], "{name}: everything the page asks for is painted");
    Rendered { name, picture }
}

/// How close a picture must be to its reference.
#[derive(Clone, Copy)]
enum Match {
    /// Every pixel equal: for pages whose text is in Ahem, where nothing depends on how glyphs are smoothed.
    Exact,
    /// For pages with real fonts, whose glyph edges can differ slightly between versions of the font libraries
    /// (FreeType, Skia): at most 3 pixels in 1,000 may differ from the reference by more than 64 levels in any channel.
    Close,
}

/// The pixels of a PNG file as red, green, blue, alpha, decoded by the engine's own PNG decoder.
fn decode_png(bytes: &[u8]) -> (u32, u32, Vec<u8>) {
    let options = imgcodec::Options { premultiply_alpha: false, apply_color_profiles: false };
    let mut decoder = imgcodec::Decoder::with_options(bytes, true, options).expect("the reference is a PNG file");
    let frame = decoder.decode_frame(0).expect("the reference decodes");
    let rgba = frame.bgra.chunks_exact(4).flat_map(|pixel| [pixel[2], pixel[1], pixel[0], pixel[3]]).collect();
    (frame.width, frame.height, rgba)
}

/// Compares the picture with `tests/reference/<name>.png`.
#[track_caller]
fn assert_matches_reference(rendered: &Rendered, how: Match) {
    let (name, picture) = (rendered.name, &rendered.picture);
    let path = test_directory().join("reference").join(format!("{name}.png"));
    let png = picture.to_png();
    if std::env::var_os("HTML_TO_PNG_WRITE_REFERENCES").is_some() {
        std::fs::write(&path, &png).unwrap_or_else(|error| panic!("{}: {error}", path.display()));
        return;
    }
    // The encoder must agree with the engine's decoder: what was written is what is read back.
    let (width, height, round_trip) = decode_png(&png);
    assert_eq!((width, height), (picture.width, picture.height), "{name}: the size of the encoded picture");
    assert!(round_trip == picture.rgba, "{name}: the encoded picture does not decode to the same pixels");

    let problem = match std::fs::read(&path) {
        Err(_) => Some(format!("there is no reference picture {}", path.display())),
        Ok(reference) => {
            let (width, height, expected) = decode_png(&reference);
            if (width, height) != (picture.width, picture.height) {
                Some(format!("the picture is {} x {}, the reference {width} x {height}", picture.width, picture.height))
            } else {
                let limit = match how {
                    Match::Exact => 0,
                    Match::Close => 64,
                };
                let differing: Vec<usize> = picture
                    .rgba
                    .chunks_exact(4)
                    .zip(expected.chunks_exact(4))
                    .enumerate()
                    .filter(|(_, (actual, expected))| actual.iter().zip(*expected).any(|(a, e)| a.abs_diff(*e) > limit))
                    .map(|(index, _)| index)
                    .collect();
                let allowed = match how {
                    Match::Exact => 0,
                    Match::Close => picture.rgba.len() / 4 * 3 / 1_000,
                };
                (differing.len() > allowed).then(|| {
                    let first = differing[0];
                    let (x, y) = (first % picture.width as usize, first / picture.width as usize);
                    format!(
                        "{} pixels differ from the reference ({allowed} allowed), the first at ({x}, {y}): painted {:?}, reference {:?}",
                        differing.len(),
                        &picture.rgba[first * 4..first * 4 + 4],
                        &expected[first * 4..first * 4 + 4]
                    )
                })
            }
        }
    };
    if let Some(problem) = problem {
        panic!("{name}: {problem}");
    }
}

/// Asserts that every pixel of the rectangle from (`left`, `top`) to (`right`, `bottom`), the last two excluded, has
/// `color`.
#[track_caller]
fn assert_area(picture: &Picture, (left, top, right, bottom): (u32, u32, u32, u32), color: [u8; 4], what: &str) {
    for y in top..bottom {
        for x in left..right {
            assert_eq!(picture.pixel(x, y), color, "{what}: pixel ({x}, {y})");
        }
    }
}

const fn rgb(red: u8, green: u8, blue: u8) -> [u8; 4] {
    [red, green, blue, 255]
}

/// Asserts that every pixel of the rectangle is within `tolerance` of `color` in each channel: for colours that
/// come from blending a see-through colour, where rounding may differ by a step.
#[track_caller]
fn assert_area_near(picture: &Picture, (left, top, right, bottom): (u32, u32, u32, u32), color: [u8; 4], tolerance: u8, what: &str) {
    for y in top..bottom {
        for x in left..right {
            let pixel = picture.pixel(x, y);
            assert!(pixel.iter().zip(color).all(|(actual, expected)| actual.abs_diff(expected) <= tolerance), "{what}: pixel ({x}, {y}) is {pixel:?}, expected about {color:?}");
        }
    }
}

/// The number of pixels of the rectangle that have exactly `color`.
fn count(picture: &Picture, (left, top, right, bottom): (u32, u32, u32, u32), color: [u8; 4]) -> usize {
    (top..bottom).flat_map(|y| (left..right).map(move |x| (x, y))).filter(|&(x, y)| picture.pixel(x, y) == color).count()
}

/// The number of pixels of the rectangle that something was drawn on: those that are not `background`. Smoothed
/// letters are mostly edge pixels, a blend of the text colour and what is behind, so text is measured by this and
/// not by its exact colour.
fn ink(picture: &Picture, (left, top, right, bottom): (u32, u32, u32, u32), background: [u8; 4]) -> usize {
    ((right - left) * (bottom - top)) as usize - count(picture, (left, top, right, bottom), background)
}

// The pages set in Ahem. Each letter is a square of the font size (10px unless said otherwise), so the comments
// below count letters: "x 10..50" is four letters from the left margin.

#[test]
fn headings_and_paragraphs() {
    let picture = render("text", 220);
    let (ink, blue, teal, red) = (rgb(34, 34, 34), rgb(0, 102, 204), rgb(0, 128, 128), rgb(170, 0, 0));

    // <h1>: 20px letters centred in a 30px line that starts under the body's 10px margin.
    assert_area(&picture, (10, 15, 130, 35), blue, "the heading's six letters");
    assert_area(&picture, (0, 0, WIDTH, 15), WHITE, "above the heading");
    assert_area(&picture, (130, 15, WIDTH, 35), WHITE, "right of the heading");
    assert_area(&picture, (0, 35, WIDTH, 53), WHITE, "the heading's bottom margin");

    // First paragraph, 10px under the heading: 38 letters fit in a line, so it breaks before "primitive:".
    assert_area(&picture, (10, 53, 50, 63), ink, "HTML");
    assert_area(&picture, (50, 53, 60, 63), WHITE, "the space after HTML");
    assert_area(&picture, (60, 53, 90, 63), ink, "and");
    assert_area(&picture, (260, 53, 340, 63), ink, "software, the last word of the first line");
    assert_area(&picture, (340, 53, WIDTH, 63), WHITE, "the rest of the first line");
    // Ahem's "p" only has the part under the baseline, 2px of a 10px letter.
    assert_area(&picture, (10, 69, 20, 77), WHITE, "the p of primitive, above the baseline");
    assert_area(&picture, (10, 77, 20, 79), ink, "the p of primitive, below the baseline");
    assert_area(&picture, (20, 69, 110, 79), ink, "rimitive:");
    assert_area(&picture, (310, 69, 390, 79), ink, "renderer, which ends at the right margin");
    assert_area(&picture, (390, 53, WIDTH, 79), WHITE, "the right margin");

    // <h2>: its 15px top margin swallows the paragraph's 10px (margins collapse); 15px letters in a 21px line.
    assert_area(&picture, (0, 79, WIDTH, 100), WHITE, "between the paragraph and the second heading");
    assert_area(&picture, (10, 100, 55, 115), teal, "The");
    assert_area(&picture, (55, 100, 70, 115), WHITE, "the space after The");
    assert_area(&picture, (70, 112, 85, 115), teal, "the p of parts");
    assert_area(&picture, (85, 100, 145, 115), teal, "arts");

    // Two more paragraphs; the last is red and indented by its 40px left margin.
    assert_area(&picture, (10, 126, 90, 136), ink, "Parsing, (a capital P is a full square)");
    assert_area(&picture, (280, 134, 290, 136), ink, "the p of painting");
    assert_area(&picture, (280, 126, 290, 134), WHITE, "the p of painting, above the baseline");
    assert_area(&picture, (10, 142, 40, 152), ink, "are, the first word of the second line");
    assert_area(&picture, (0, 165, 50, 181), WHITE, "the indent of the last paragraph");
    assert_area(&picture, (50, 168, 90, 178), red, "Take");
    assert_area(&picture, (0, 181, WIDTH, 220), WHITE, "below the last paragraph");

    assert_matches_reference(&picture, Match::Exact);
}

#[test]
fn colours_borders_margins_and_padding() {
    let picture = render("boxes", 220);
    let page = rgb(238, 238, 255);
    let yellow = rgb(255, 221, 0);
    let (red, green, blue, orange) = (rgb(204, 0, 0), rgb(0, 102, 0), rgb(0, 0, 204), rgb(255, 136, 0));

    // The root element's background covers the whole picture, not only the root's box.
    assert_area(&picture, (0, 0, WIDTH, 10), page, "above the body");
    assert_area(&picture, (350, 0, WIDTH, 110), page, "right of the boxes");
    assert_area(&picture, (370, 110, WIDTH, 220), page, "right of the block");

    // Solid: a 5px ring around the background.
    assert_area(&picture, (10, 10, 70, 15), red, "solid, top");
    assert_area(&picture, (10, 45, 70, 50), red, "solid, bottom");
    assert_area(&picture, (10, 10, 15, 50), red, "solid, left");
    assert_area(&picture, (65, 10, 70, 50), red, "solid, right");
    assert_area(&picture, (15, 15, 65, 45), yellow, "solid, inside");
    assert_area(&picture, (70, 10, 80, 50), page, "the margin between the first two boxes");

    // Double: 9px split into line, gap, line of 3px each; the background shows in the gap.
    assert_area(&picture, (80, 10, 140, 13), green, "double, outer line");
    assert_area(&picture, (83, 13, 137, 16), yellow, "double, gap");
    assert_area(&picture, (86, 16, 134, 19), green, "double, inner line");
    assert_area(&picture, (89, 19, 131, 41), yellow, "double, inside");

    // Dashed and dotted: the corners are painted, and the background shows between the dashes somewhere along
    // each side. Where exactly is the reference picture's business.
    assert_area(&picture, (150, 10, 154, 14), blue, "dashed, top left corner");
    assert_area(&picture, (206, 46, 210, 50), blue, "dashed, bottom right corner");
    assert!(count(&picture, (150, 10, 210, 14), yellow) > 0, "dashed: gaps along the top");
    assert!(count(&picture, (150, 10, 154, 50), yellow) > 0, "dashed: gaps along the left");
    assert!(count(&picture, (220, 10, 280, 16), rgb(136, 0, 136)) > 0, "dotted: dots along the top");
    assert!(count(&picture, (220, 10, 280, 16), yellow) > 0, "dotted: gaps along the top");
    assert_area(&picture, (226, 16, 274, 44), yellow, "dotted, inside");

    // Four sides of different widths and colours meet in diagonal joins.
    assert_area(&picture, (295, 10, 345, 20), red, "mixed, top");
    assert_area(&picture, (295, 40, 345, 50), blue, "mixed, bottom");
    assert_area(&picture, (290, 20, 295, 40), orange, "mixed, left");
    assert_area(&picture, (345, 20, 350, 40), green, "mixed, right");
    assert_eq!(picture.pixel(294, 11), red, "mixed: above the join in the top left corner");
    assert_eq!(picture.pixel(291, 18), orange, "mixed: below the join in the top left corner");
    assert_eq!(picture.pixel(345, 11), red, "mixed: above the join in the top right corner");
    assert_eq!(picture.pixel(348, 18), green, "mixed: below the join in the top right corner");

    // The 3D styles: the colour and a darker shade of it (two thirds), lit from the top left.
    let (light, dark) = (rgb(153, 153, 153), rgb(102, 102, 102));
    assert_area(&picture, (16, 60, 64, 63), dark, "groove, top, outer half");
    assert_area(&picture, (16, 63, 64, 66), light, "groove, top, inner half");
    assert_area(&picture, (16, 97, 64, 100), light, "groove, bottom, outer half");
    assert_area(&picture, (86, 60, 134, 63), light, "ridge, top, outer half");
    assert_area(&picture, (86, 63, 134, 66), dark, "ridge, top, inner half");
    assert_area(&picture, (156, 60, 204, 66), dark, "inset, top");
    assert_area(&picture, (150, 66, 156, 94), dark, "inset, left");
    assert_area(&picture, (156, 94, 204, 100), light, "inset, bottom");
    assert_area(&picture, (226, 60, 274, 66), light, "outset, top");
    assert_area(&picture, (226, 94, 274, 100), dark, "outset, bottom");
    assert_area(&picture, (274, 66, 280, 94), dark, "outset, right");

    // background-clip: content-box. The border is a quarter black over the page's colour, the padding shows the
    // page, and the yellow is only behind the content.
    assert_area_near(&picture, (290, 60, 350, 65), rgb(178, 178, 191), 2, "see-through border over the page");
    assert_area(&picture, (295, 65, 345, 70), page, "padding, top");
    assert_area(&picture, (295, 70, 300, 90), page, "padding, left");
    assert_area(&picture, (300, 70, 340, 90), yellow, "content");

    // Nested blocks: padding, then margins that collapse between the two children (15px, not 15 + 5).
    let teal = rgb(0, 136, 136);
    assert_area(&picture, (0, 100, WIDTH, 110), page, "between the rows and the block");
    assert_area(&picture, (30, 110, 370, 135), teal, "padding and the first child's margin");
    assert_area(&picture, (40, 135, 360, 155), WHITE, "first child");
    assert_area(&picture, (40, 155, 360, 170), teal, "the collapsed margin between the children");
    assert_area(&picture, (40, 170, 60, 190), orange, "second child's left border");
    assert_area(&picture, (60, 170, 360, 190), WHITE, "second child");
    assert_area(&picture, (30, 190, 370, 215), teal, "the last margin and padding");
    assert_area(&picture, (0, 215, WIDTH, 220), page, "below the block");

    assert_matches_reference(&picture, Match::Exact);
}

#[test]
fn floats() {
    let picture = render("floats", 220);
    let ink = rgb(51, 51, 51);
    let (green, cream) = (rgb(221, 255, 221), rgb(255, 255, 221));

    // Floats are painted over the backgrounds of the blocks they are in, and text keeps clear of them.
    assert_area(&picture, (10, 10, 90, 60), rgb(204, 0, 0), "left float");
    assert_area(&picture, (330, 10, 390, 80), rgb(0, 0, 204), "right float");
    assert_area(&picture, (90, 10, 100, 60), green, "the paragraph's background in the float's margin");
    assert_area(&picture, (100, 15, 140, 25), ink, "Text, right of the left float");
    assert_area(&picture, (140, 15, 150, 25), green, "the space after Text");
    assert_area(&picture, (290, 15, 320, 25), ink, "the, the last word that fits between the floats");
    assert_area(&picture, (320, 10, 330, 80), green, "the right float's margin");
    assert_area(&picture, (100, 55, 150, 65), ink, "under: the third line still starts beside the left float");
    // The fourth line is below the left float, so it starts at the margin.
    assert_area(&picture, (10, 75, 50, 85), ink, "gets");
    assert_area(&picture, (60, 83, 70, 85), ink, "the p of past");
    assert_area(&picture, (10, 86, 390, 90), green, "the paragraph's background under its last line");
    assert_area(&picture, (0, 90, WIDTH, 100), WHITE, "between the paragraphs");

    // A see-through float that starts in the second paragraph and hangs through the third: half purple over
    // whatever is under it, which shows what was painted before the float.
    assert_area_near(&picture, (10, 100, 40, 120), rgb(191, 127, 174), 2, "float over its own paragraph's background");
    assert_area(&picture, (40, 105, 120, 115), ink, "Cleared.");
    assert_area(&picture, (120, 100, 390, 120), cream, "the rest of the second paragraph");
    assert_area_near(&picture, (10, 120, 40, 130), rgb(191, 127, 191), 2, "float over the gap between the paragraphs");
    assert_area_near(&picture, (10, 130, 40, 150), rgb(174, 127, 174), 2, "float over the next paragraph's background");
    assert_area(&picture, (40, 135, 70, 145), ink, "The: text of the next paragraph moves out of the float's way");
    assert_area_near(&picture, (10, 150, 40, 160), rgb(191, 127, 191), 2, "float below the last paragraph");
    assert_area(&picture, (0, 160, WIDTH, 220), WHITE, "below everything");

    assert_matches_reference(&picture, Match::Exact);
}

#[test]
fn stacking_order() {
    let picture = render("stacking", 300);
    let (red, green, blue, yellow) = (rgb(204, 0, 0), rgb(0, 102, 0), rgb(0, 0, 204), rgb(255, 221, 0));

    // z-index 3, 2, 1 in document order: the first box is on top although it comes first.
    assert_area(&picture, (20, 20, 120, 120), red, "z-index 3, whole");
    assert_area(&picture, (120, 60, 160, 160), green, "z-index 2, right of the box above it");
    assert_area(&picture, (60, 120, 120, 160), green, "z-index 2, below the box above it");
    assert_area(&picture, (160, 100, 200, 200), blue, "z-index 1, right");
    assert_area(&picture, (100, 160, 160, 200), blue, "z-index 1, below");
    // A positioned box without z-index is above the page's flow but below every positive z-index.
    assert_area(&picture, (200, 140, 240, 240), yellow, "no z-index, right");
    assert_area(&picture, (140, 200, 200, 240), yellow, "no z-index, below");

    // A negative z-index is below the flow: the plain block and its text cover it.
    let (purple, teal) = (rgb(136, 0, 136), rgb(0, 170, 170));
    assert_area(&picture, (230, 20, 330, 60), purple, "z-index -1, above the block");
    assert_area(&picture, (230, 60, 260, 120), purple, "z-index -1, left of the block");
    assert_area(&picture, (260, 60, 300, 70), WHITE, "the block's text");
    assert_area(&picture, (300, 60, 360, 70), teal, "the block, right of its text");
    assert_area(&picture, (260, 70, 360, 160), teal, "the block, over the box with z-index -1");

    // A stacking context keeps its children together: the child's z-index of 9 is counted inside its parent's
    // z-index of 0, so a sibling of the parent with z-index 1 covers it.
    let (grey, black, orange) = (rgb(153, 153, 153), rgb(0, 0, 0), rgb(255, 136, 0));
    assert_area(&picture, (240, 170, 340, 200), grey, "the context's own box, above its child");
    assert_area(&picture, (240, 200, 270, 270), grey, "the context's own box, left of its child");
    assert_area(&picture, (270, 200, 300, 300), black, "the child, left of the box that covers it");
    assert_area(&picture, (300, 200, 370, 230), black, "the child, above the box that covers it");
    assert_area(&picture, (360, 230, 370, 300), black, "the child, right of the box that covers it");
    assert_area(&picture, (300, 270, 370, 300), black, "the child, below the box that covers it");
    assert_area(&picture, (300, 230, 360, 270), orange, "z-index 1 over the child with z-index 9");

    assert_matches_reference(&picture, Match::Exact);
}

#[test]
fn inline_boxes_and_text_decoration() {
    let picture = render("inline", 260);
    let ink = rgb(51, 51, 51);

    // A background on an inline box: one piece per line, as tall as the letters, visible in the spaces.
    let yellow = rgb(255, 221, 0);
    assert_area(&picture, (10, 15, 60, 25), ink, "Plain");
    assert_area(&picture, (60, 15, 70, 25), WHITE, "the space before the marked words");
    assert_area(&picture, (70, 15, 130, 25), ink, "marked");
    assert_area(&picture, (130, 15, 140, 25), yellow, "the space after marked");
    assert_area(&picture, (190, 10, WIDTH, 30), WHITE, "after the first line: the space the line broke at has no background");
    assert_area(&picture, (50, 35, 60, 45), yellow, "second line, the space after that");
    assert_area(&picture, (90, 35, 100, 43), yellow, "the p of wrap, above the baseline");
    assert_area(&picture, (90, 43, 100, 45), ink, "the p of wrap, below the baseline");
    assert_area(&picture, (10, 30, 170, 35), WHITE, "above the second line's letters: the background is not as tall as the line");
    assert_area(&picture, (70, 55, 80, 65), yellow, "third line, the space after second");
    assert_area(&picture, (120, 55, 130, 65), WHITE, "the space after the marked words");

    // A border on an inline box that breaks: open where the box continues on the next line.
    let (red, pink) = (rgb(204, 0, 0), rgb(255, 238, 238));
    assert_area(&picture, (60, 93, 186, 95), red, "first piece, top border");
    assert_area(&picture, (60, 105, 186, 107), red, "first piece, bottom border");
    assert_area(&picture, (60, 93, 62, 107), red, "first piece, left border");
    assert_area(&picture, (62, 95, 66, 105), pink, "first piece, left padding");
    assert_area(&picture, (66, 95, 126, 105), ink, "framed");
    assert_area(&picture, (126, 95, 136, 105), pink, "the space after framed");
    assert_area(&picture, (186, 90, WIDTH, 110), WHITE, "right of the first piece: no border where it breaks");
    assert_area(&picture, (10, 113, 186, 115), red, "second piece, top border");
    assert_area(&picture, (10, 115, 70, 125), ink, "broken, at the left edge: no border or padding where the box continues");
    assert_area(&picture, (180, 115, 184, 125), pink, "second piece, right padding");
    assert_area(&picture, (184, 113, 186, 127), red, "second piece, right border");
    assert_area(&picture, (10, 135, 50, 145), ink, "end. on a line of its own");

    // Decoration lines, visible in the spaces between the words they decorate.
    let (blue, grey, green) = (rgb(0, 0, 204), rgb(136, 136, 136), rgb(0, 102, 0));
    assert_area(&picture, (10, 175, 50, 185), blue, "link");
    assert_area(&picture, (50, 175, 60, 184), WHITE, "the space in the link, above the underline");
    assert_area(&picture, (50, 184, 60, 185), blue, "the underline, 1px under the baseline");
    assert_area(&picture, (90, 175, 120, 185), ink, "and: not underlined");
    assert_area(&picture, (80, 175, 90, 185), WHITE, "the space after the link: not underlined");
    assert_eq!(count(&picture, (150, 175, 160, 185), grey), 10, "the line through the space of the deleted words: one row");
    assert_eq!(count(&picture, (150, 178, 160, 182), grey), 10, "the line through is in the middle of the letters");
    assert_area(&picture, (30, 195, 40, 196), green, "the overline, at the top of the letters");
    assert_area(&picture, (30, 196, 40, 205), WHITE, "the space under the overline");

    // An inline-block is placed in the line as one box: 30 x 14, centred on the middle of the small letters.
    assert_area(&picture, (85, 192, 115, 206), green, "the inline-block");
    assert_area(&picture, (70, 190, 85, 210), WHITE, "left of the inline-block: a space and its margin");
    assert_area(&picture, (130, 195, 140, 205), ink, "x after the inline-block");

    // Larger letters make the line taller. The underline belongs to the outer box: it keeps that box's colour
    // and position under the inner box's teal letters.
    let (purple, teal) = (rgb(170, 0, 170), rgb(0, 136, 136));
    assert_area(&picture, (10, 230, 70, 250), purple, "Big");
    assert_area(&picture, (70, 247, 90, 248), purple, "the underline in the space");
    assert_area(&picture, (70, 230, 90, 247), WHITE, "the space above the underline");
    assert_area(&picture, (90, 230, 170, 250), teal, "teal");

    assert_matches_reference(&picture, Match::Exact);
}

#[test]
fn overflow_clipping() {
    let picture = render("overflow", 200);
    let (frame, inside) = (rgb(51, 51, 51), rgb(238, 238, 238));

    // overflow: hidden cuts the content at the inner edge of the border.
    assert_area(&picture, (15, 15, 135, 45), rgb(204, 0, 0), "the wide child, cut at the right");
    assert_area(&picture, (135, 10, 140, 80), frame, "the right border, not painted over");
    assert_area(&picture, (140, 10, 180, 80), WHITE, "right of the box: nothing of the wide child");
    assert_area(&picture, (75, 45, 115, 75), rgb(0, 0, 204), "the tall child, cut at the bottom");
    assert_area(&picture, (15, 45, 75, 75), inside, "the box's own background");
    assert_area(&picture, (10, 75, 140, 80), frame, "the bottom border, not painted over");
    assert_area(&picture, (10, 80, 140, 100), WHITE, "below the box: nothing of the tall child");
    // A positioned child whose containing block is outside the clipping box is not cut by it.
    assert_area(&picture, (180, 20, 240, 50), rgb(0, 102, 0), "the positioned child that escapes");

    // Text that does not wrap is cut too, and so is a positioned child when the clipping box contains it.
    assert_area(&picture, (15, 110, 45, 120), frame, "Cli");
    assert_area(&picture, (45, 110, 65, 118), inside, "pp, above the baseline");
    assert_area(&picture, (65, 110, 85, 120), frame, "ed");
    assert_area(&picture, (95, 110, 135, 120), frame, "text");
    assert_area(&picture, (140, 100, WIDTH, 200), WHITE, "right of the second box: the rest of the line is cut");
    assert_area(&picture, (105, 135, 135, 165), rgb(255, 136, 0), "the positioned child, cut at the right and bottom");
    assert_area(&picture, (10, 165, 140, 170), frame, "the second box's bottom border");
    assert_area(&picture, (0, 170, WIDTH, 200), WHITE, "below the second box");

    assert_matches_reference(&picture, Match::Exact);
}

// The pages set in a real font (Poppins, in tests/fonts). Glyph edges are smoothed, so these check boxes exactly
// and text by its ink.

#[test]
fn an_article() {
    let picture = render("article", 340);
    let (paper, navy, red) = (rgb(246, 244, 239), rgb(29, 53, 87), rgb(230, 57, 70));

    // The header: 14px padding, a 28px and a 20px line, 14px padding, then a 4px border.
    assert_area(&picture, (0, 0, WIDTH, 14), navy, "the header's top padding");
    assert_area(&picture, (0, 14, 20, 76), navy, "the header's left padding");
    assert_area(&picture, (0, 76, WIDTH, 80), red, "the header's bottom border");
    let title = count(&picture, (20, 14, 200, 42), WHITE);
    assert!(title > 300, "the title, white on navy ({title} pixels)");
    assert_eq!(count(&picture, (20, 42, 380, 62), WHITE), 0, "the subtitle is not white");
    let subtitle = ink(&picture, (20, 42, 380, 62), navy);
    assert!(subtitle > 300, "the subtitle ({subtitle} pixels)");
    assert!(count(&picture, (20, 42, 380, 62), rgb(168, 218, 220)) > 0, "the subtitle is light blue");

    // The body's background fills the picture; the floated note has a 1px border around white.
    assert_area(&picture, (0, 80, 20, 340), paper, "the left margin of the page");
    assert_area(&picture, (0, 80, WIDTH, 96), paper, "the padding above the article");
    assert_area(&picture, (252, 100, 380, 101), rgb(204, 204, 221), "the note's top border");
    assert_area(&picture, (252, 100, 253, 166), rgb(204, 204, 221), "the note's left border");
    assert_area(&picture, (253, 101, 379, 108), WHITE, "the note's top padding");
    let note_heading = ink(&picture, (261, 109, 371, 125), WHITE);
    assert!(note_heading > 100, "the note's heading ({note_heading} pixels)");
    assert!(count(&picture, (261, 109, 371, 125), red) > 0, "the note's heading is red");
    assert_area(&picture, (238, 96, 252, 166), paper, "the note's left margin keeps the text away");

    // The heading and first paragraph start below the top padding. Stop at the float's left margin.
    let heading = ink(&picture, (20, 96, 238, 118), paper);
    assert!(heading > 400, "the article heading ({heading} pixels)");
    let first_paragraph = ink(&picture, (20, 124, 238, 204), paper);
    assert!(first_paragraph > 1_500, "the first article paragraph ({first_paragraph} pixels)");

    // The quote: a 4px bar on the left of a tinted box as wide as the article. It comes after a heading (22px and
    // a 6px margin), a paragraph of four 20px lines and the 10px between paragraphs.
    let (bar, tint) = (rgb(69, 123, 157), rgb(233, 238, 242));
    let quote_top = 96 + 22 + 6 + 4 * 20 + 10;
    assert_area(&picture, (20, quote_top - 10, 380, quote_top), paper, "the margin above the quote");
    assert_area(&picture, (20, quote_top, 24, quote_top + 28), bar, "the quote's bar: 4px padding, a 20px line, 4px padding");
    assert_area(&picture, (24, quote_top, 36, quote_top + 28), tint, "the quote's left padding");
    assert_area(&picture, (36, quote_top, 380, quote_top + 4), tint, "the quote's top padding");
    assert_area(&picture, (20, quote_top + 28, 380, quote_top + 38), paper, "the margin below the quote");

    let quote = ink(&picture, (36, quote_top + 4, 368, quote_top + 24), tint);
    assert!(quote > 500, "the quote's text ({quote} pixels)");
    let second_paragraph_top = quote_top + 38;
    let second_paragraph = ink(&picture, (20, second_paragraph_top, 380, second_paragraph_top + 40), paper);
    assert!(second_paragraph > 1_000, "the second article paragraph ({second_paragraph} pixels)");

    // The footer clears the float and starts with a dashed line: paper shows between the dashes.
    // It comes after the quote's margin, a paragraph of two lines and that paragraph's margin.
    let footer_top = second_paragraph_top + 2 * 20 + 10;
    let dashes = count(&picture, (20, footer_top, 380, footer_top + 1), rgb(153, 153, 170));
    let gaps = count(&picture, (20, footer_top, 380, footer_top + 1), paper);
    assert!(dashes > 100 && gaps > 100 && dashes + gaps == 360, "a dashed line: {dashes} pixels of dashes, {gaps} of gaps");
    assert_area(&picture, (20, footer_top + 1, 380, footer_top + 7), paper, "the footer's top padding");
    let footer_text = 360 * 20 - count(&picture, (20, footer_top + 7, 380, footer_top + 27), paper);
    assert!(footer_text > 200, "the footer's text ({footer_text} pixels)");

    assert_matches_reference(&picture, Match::Close);
}

#[test]
fn fonts() {
    let picture = render("fonts", 220);

    // 32px letters in a 40px line under the 12px margin.
    let large = count(&picture, (12, 12, WIDTH, 52), rgb(181, 23, 158));
    assert!(large > 500, "the large line is drawn in its colour ({large} pixels)");
    assert_area(&picture, (0, 0, WIDTH, 12), WHITE, "the margin above the first line");

    // The same size in two fonts on one line: Ahem's squares sit on the same baseline as Poppins' letters.
    let blue = rgb(67, 97, 238);
    assert_area(&picture, (12, 119, 92, 139), blue, "Ahem, 20px squares");
    assert_area(&picture, (92, 116, 112, 141), WHITE, "the space between the fonts");
    let mixed = ink(&picture, (112, 116, 200, 141), WHITE);
    assert!(mixed > 200, "mixed, in Poppins ({mixed} pixels)");
    assert!(count(&picture, (112, 116, 200, 141), blue) > 0, "mixed has the colour of the squares");
    assert_eq!(ink(&picture, (112, 139, 200, 141), WHITE), 0, "no letter of mixed goes below Ahem's squares");

    // The underline has its own colour and runs the width of the word.
    let underline = rgb(230, 57, 70);
    let underlined_rows: Vec<u32> = (60..84).filter(|&y| count(&picture, (12, y, WIDTH, y + 1), underline) > 40).collect();
    assert!(!underlined_rows.is_empty() && underlined_rows.len() <= 2, "one thin underline: rows {underlined_rows:?}");

    // A family that does not exist falls back to the next in the list, so the text is there.
    let fallback = ink(&picture, (12, 149, 300, 173), WHITE);
    assert!(fallback > 300, "the text with a missing first family ({fallback} pixels)");
    assert!(count(&picture, (12, 149, 300, 173), rgb(42, 157, 143)) > 0, "the text with a missing first family has its colour");
    let small = ink(&picture, (12, 92, 330, 108), WHITE);
    assert!(small > 300, "small print, inside its 16px line ({small} pixels)");
    assert_area(&picture, (0, 173, WIDTH, 220), WHITE, "below the last line");

    assert_matches_reference(&picture, Match::Close);
}

#[test]
fn bold_is_heavier_than_regular() {
    use_test_fonts();
    // The same word in the two weights of the test font: the bold file is used for 700, so there is more ink.
    let ink = |weight: u32| {
        let html = format!("<!DOCTYPE html><body style='margin: 10px; font: {weight} 40px/50px Poppins'>Weight");
        let picture = html_to_png::render(&html, &Options { width: 300, height: 70, ..Options::default() }).expect("renders");
        assert_eq!(picture.not_painted, [""; 0]);
        count(&picture, (0, 0, 300, 70), rgb(0, 0, 0))
    };
    let (regular, bold) = (ink(400), ink(700));
    assert!(regular > 500, "the word is drawn ({regular} black pixels)");
    assert!(bold * 2 > regular * 3, "bold has at least half as much ink again: {bold} against {regular} black pixels");
}

// The options and the errors of the example itself.

#[test]
fn scale_makes_a_larger_picture_of_the_same_page() {
    use_test_fonts();
    let picture = html_to_png::render(&page("boxes"), &Options { width: WIDTH, height: 220, scale: 2.0, ..Options::default() }).expect("renders");
    assert_eq!((picture.width, picture.height), (800, 440));
    // Everything is twice as large, in whole device pixels.
    assert_area(&picture, (20, 20, 140, 30), rgb(204, 0, 0), "solid border, top, 10 device pixels");
    assert_area(&picture, (30, 30, 130, 90), rgb(255, 221, 0), "inside the solid border");
    assert_area(&picture, (80, 270, 720, 310), WHITE, "the first nested child");

    // A scale that is not a whole number: borders stay whole device pixels wide, so their edges stay sharp.
    let picture = html_to_png::render(&page("boxes"), &Options { width: WIDTH, height: 220, scale: 1.5, ..Options::default() }).expect("renders");
    assert_eq!((picture.width, picture.height), (600, 330));
    // The 5px border is 7.5 device pixels, drawn as 7; the box starts at 15.
    assert_area(&picture, (15, 15, 105, 22), rgb(204, 0, 0), "solid border, top");
    assert_area(&picture, (22, 22, 98, 68), rgb(255, 221, 0), "inside the solid border");
}

#[test]
fn the_background_can_be_left_transparent() {
    use_test_fonts();
    let html = "<!DOCTYPE html><body style='margin: 10px'><div style='height: 20px; background: rgb(0, 128, 0)'></div>";
    let options = Options { width: 100, height: 50, scale: 1.0, background: None };
    let picture = html_to_png::render(html, &options).expect("renders");
    assert_area(&picture, (0, 0, 100, 10), [0, 0, 0, 0], "nothing painted above the block");
    assert_area(&picture, (10, 10, 90, 30), rgb(0, 128, 0), "the block");
    assert_area(&picture, (0, 30, 100, 50), [0, 0, 0, 0], "nothing painted below the block");

    // The same page over a colour of the caller's choice.
    let picture = html_to_png::render(html, &Options { background: Some([10, 20, 30, 255]), ..options }).expect("renders");
    assert_area(&picture, (0, 0, 100, 10), rgb(10, 20, 30), "the chosen background");
}

#[test]
fn the_display_list_records_what_is_drawn() {
    use_test_fonts();
    let html = "<!DOCTYPE html><body style='margin: 0; font: 10px Ahem'><div style='background: green; overflow: hidden'>text</div>";
    let (list, not_painted) = html_to_png::display_list(html, &Options { width: 100, height: 50, ..Options::default() }).expect("records");
    assert_eq!(not_painted, [""; 0]);
    let names = list.item_names();
    // The white under the page and the block's background are rectangles; the text is a run of glyphs inside
    // the block's clip.
    assert_eq!(names.iter().filter(|name| name.starts_with("fill-rect")).count(), 2, "{names:?}");
    let position = |wanted: &str| names.iter().position(|name| name == wanted).unwrap_or_else(|| panic!("no {wanted} in {names:?}"));
    assert!(position("clip") < position("draw-glyphs"), "{names:?}");
    assert!(position("save") < position("clip") && position("draw-glyphs") < position("restore"), "{names:?}");
}

#[test]
fn an_empty_document_is_a_blank_picture() {
    use_test_fonts();
    let picture = html_to_png::render("", &Options { width: 20, height: 10, ..Options::default() }).expect("renders");
    assert_eq!((picture.width, picture.height), (20, 10));
    assert_area(&picture, (0, 0, 20, 10), WHITE, "a blank page");
}

#[test]
fn what_is_not_painted_is_said() {
    use_test_fonts();
    let html = "<!DOCTYPE html><style>div { height: 20px; background: silver; border-radius: 5px; box-shadow: 0 0 5px black }</style><div></div><p style='text-shadow: 1px 1px red; letter-spacing: 2px'>text</p><ul><li>item</li></ul>";
    let picture = html_to_png::render(html, &Options { width: 100, height: 100, ..Options::default() }).expect("renders");
    assert_eq!(
        picture.not_painted,
        ["`box-shadow` on <div>", "`border-radius` on <div>", "`text-shadow` on <p>", "`letter-spacing` (the text is drawn without it) on <p>", "the list marker on <li>"]
    );
}

/// A replaced element is laid out from its attributes or style without loading anything, so it has a box, and its
/// background and border are painted like any box's. What it shows is not drawn, and the picture says so.
#[test]
fn a_replaced_element_is_a_box_and_its_content_is_noted() {
    use_test_fonts();
    let html = "<!DOCTYPE html><body style='margin: 0'>\
        <img src=missing.png style='display: block; width: 50px; height: 10px; background: #008080'>\
        <canvas width=40 height=10 style='display: block'></canvas>\
        <iframe style='display: block; border: 0; width: 40px; height: 10px'></iframe>";
    let picture = html_to_png::render(html, &Options { width: 100, height: 50, ..Options::default() }).expect("renders");
    assert_eq!(picture.not_painted, ["the image on <img>", "the drawing on <canvas>", "the document on <iframe>"]);
    assert_area(&picture, (0, 0, 50, 10), rgb(0, 128, 128), "the image's box has its background");
    assert_area(&picture, (50, 0, 100, 10), WHITE, "the page beside the image");
    assert_area(&picture, (0, 10, 100, 50), WHITE, "the canvas and the frame draw nothing");
}

#[test]
fn what_cannot_be_rendered_is_an_error() {
    use_test_fonts();
    let options = Options { width: 100, height: 100, ..Options::default() };

    // Layout names what it cannot lay out yet: flex, grid and columns, among others.
    let error = html_to_png::render("<!DOCTYPE html><div style='display: flex'><p>item</p></div>", &options).expect_err("flex is not laid out yet");
    assert!(matches!(error, html_to_png::Error::Layout(_)), "{error}");
    assert!(error.to_string().contains("<div>"), "the error names the element: {error}");

    // Opacity needs a transparency layer, which cannot be recorded yet: an error, not a wrong picture.
    let error = html_to_png::render("<!DOCTYPE html><div style='opacity: 0.5'>faint</div>", &options).expect_err("opacity is not painted yet");
    assert!(matches!(error, html_to_png::Error::NotSupported(_)), "{error}");
    assert!(error.to_string().contains("opacity"), "{error}");

    // A picture needs a size.
    let error = html_to_png::render("", &Options { width: 0, ..options.clone() }).expect_err("no width");
    assert!(matches!(error, html_to_png::Error::PictureSize { width: 0, height: 100 }), "{error}");
    let error = html_to_png::render("", &Options { scale: f32::NAN, ..options }).expect_err("no scale");
    assert!(matches!(error, html_to_png::Error::PictureSize { .. }), "{error}");
}
