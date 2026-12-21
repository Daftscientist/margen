//! The Unicode Consortium's conformance files for the algorithms `webleaf::unicode` provides (Unicode 18.0.0, the
//! version of ICU4X's compiled data). Each file is the one the standard's own implementations are tested with.
#![cfg(all(
    feature = "unicode-normalization",
    feature = "unicode-case",
    feature = "unicode-bidi",
    feature = "unicode-words",
    feature = "unicode-graphemes",
    feature = "unicode-lines"
))]

use std::io::Read;
use webleaf::unicode::*;

fn read_gz(name: &str) -> String {
    let path = format!("{}/tests/data/unicode/{name}.txt.gz", env!("CARGO_MANIFEST_DIR"));
    let mut text = String::new();
    flate2::read::GzDecoder::new(std::fs::File::open(path).unwrap())
        .read_to_string(&mut text)
        .unwrap();
    text
}

fn cps(hex: &str) -> String {
    hex.split_whitespace()
        .map(|h| char::from_u32(u32::from_str_radix(h, 16).unwrap()).unwrap())
        .collect()
}

/// Parse a `÷ 0041 × 0042 ÷` line into its text and the byte offsets of the ÷ marks.
fn break_line(line: &str) -> Option<(String, Vec<usize>)> {
    let data = line.split('#').next().unwrap().trim();
    if data.is_empty() {
        return None;
    }
    let (mut text, mut breaks) = (String::new(), vec![]);
    for token in data.split_whitespace() {
        match token {
            "÷" => breaks.push(text.len()),
            "×" => {}
            hex => text.push(char::from_u32(u32::from_str_radix(hex, 16).unwrap()).unwrap()),
        }
    }
    Some((text, breaks))
}

/// Run a break test file. `known_failures` is how many lines are known to differ (recorded in
/// docs/cut/leaf-components.md); the test fails if more lines differ, and also if fewer do, so an improvement in a
/// new release of the library is noticed and the record updated.
fn run_break_test(file: &str, known_failures: usize, actual: impl Fn(&str) -> Vec<usize>) {
    let (mut pass, mut total) = (0, 0);
    for line in read_gz(file).lines() {
        let Some((text, expected)) = break_line(line) else {
            continue;
        };
        total += 1;
        // The files write no break at the start of the text; the libraries always report offset 0.
        let got: Vec<usize> = actual(&text).into_iter().filter(|&o| o != 0).collect();
        let expected: Vec<usize> = expected.into_iter().filter(|&o| o != 0).collect();
        if got == expected {
            pass += 1;
        } else if total - pass <= 5 {
            println!("  FAIL {file} {line}\n    got {got:?}");
        }
    }
    println!("{file}: {pass}/{total}");
    assert_eq!(total - pass, known_failures, "{file}");
}

#[test]
fn line_break_test() {
    // ICU4X 2.4's stable line breaker follows UAX #14 as of Unicode 16/17; the 18.0.0 file adds rule changes.
    run_break_test("LineBreakTest-18.0.0", 328, |t| {
        line_breaks(t, LineBreakOptions::default())
            .iter()
            .map(|b| b.offset)
            .collect()
    });
}

#[test]
fn grapheme_break_test() {
    // The ten lines are the conjunct rule GB9c as the 18.0.0 file words it.
    run_break_test("GraphemeBreakTest-18.0.0", 10, grapheme_boundaries);
}

#[test]
fn word_break_test() {
    run_break_test("WordBreakTest-18.0.0", 0, |t| {
        word_boundaries(t).iter().map(|b| b.offset).collect()
    });
}

#[test]
fn sentence_break_test() {
    run_break_test("SentenceBreakTest-18.0.0", 0, sentence_boundaries);
}

/// The invariants NormalizationTest.txt lists for each line (columns c1..c5).
#[test]
fn normalization_test() {
    let (mut checked, mut failed) = (0, 0);
    for line in read_gz("NormalizationTest-18.0.0").lines() {
        let data = line.split('#').next().unwrap().trim();
        if data.is_empty() || data.starts_with('@') {
            continue;
        }
        let c: Vec<String> = data.split(';').take(5).map(cps).collect();
        let n = |t: &str, f| normalize(t, f).into_owned();
        use Normalization::*;
        let ok = n(&c[0], Nfc) == c[1]
            && n(&c[1], Nfc) == c[1]
            && n(&c[2], Nfc) == c[1]
            && n(&c[3], Nfc) == c[3]
            && n(&c[4], Nfc) == c[3]
            && n(&c[0], Nfd) == c[2]
            && n(&c[1], Nfd) == c[2]
            && n(&c[2], Nfd) == c[2]
            && n(&c[3], Nfd) == c[4]
            && n(&c[4], Nfd) == c[4]
            && c.iter().all(|x| n(x, Nfkc) == c[3] && n(x, Nfkd) == c[4])
            && is_normalized(&c[1], Nfc)
            && is_normalized(&c[2], Nfd)
            && is_normalized(&c[3], Nfkc)
            && is_normalized(&c[4], Nfkd);
        checked += 1;
        if !ok {
            failed += 1;
            if failed <= 5 {
                println!("  FAIL NormalizationTest {line}");
            }
        }
    }
    println!("NormalizationTest-18.0.0: {}/{checked}", checked - failed);
    assert_eq!(failed, 0);
}

/// BidiCharacterTest.txt: paragraph level and resolved levels (levels shown as `x` belong to characters the
/// algorithm removes and are not compared).
#[test]
fn bidi_character_test() {
    let (mut checked, mut failed) = (0, 0);
    for line in read_gz("BidiCharacterTest-18.0.0").lines() {
        let data = line.split('#').next().unwrap().trim();
        if data.is_empty() || data.starts_with('@') {
            continue;
        }
        let f: Vec<&str> = data.split(';').collect();
        let text = cps(f[0]);
        let base = match f[1] {
            "0" => Some(0),
            "1" => Some(1),
            _ => None,
        };
        let want_level: u8 = f[2].parse().unwrap();
        let want_levels: Vec<Option<u8>> = f[3].split_whitespace().map(|l| l.parse().ok()).collect();
        let paragraphs = bidi_paragraphs(&text, base);
        checked += 1;
        let ok = paragraphs.first().is_some_and(|p| {
            // One resolved level per character: take the level of the character's first byte.
            let got: Vec<u8> = text.char_indices().map(|(i, _)| p.levels[i]).collect();
            p.level == want_level
                && got.len() == want_levels.len()
                && got.iter().zip(&want_levels).all(|(g, w)| w.is_none_or(|w| *g == w))
        });
        if !ok {
            failed += 1;
            if failed <= 5 {
                println!("  FAIL BidiCharacterTest {line}");
            }
        }
    }
    println!("BidiCharacterTest-18.0.0: {}/{checked}", checked - failed);
    // One line differs: a tab between a bracket pair in an Arabic-digit run (docs/cut/leaf-components.md).
    assert_eq!(failed, 1);
}
