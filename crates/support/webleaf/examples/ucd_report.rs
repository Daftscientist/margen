//! Runs the Unicode conformance files in a directory against `webleaf::unicode` (ICU4X) and prints one line per file:
//! the same lines `compare/icu_conformance.cpp` prints for the system ICU, so the two can be read side by side.
//!
//!   cargo run -p webleaf --release --example ucd_report -- <directory with the six plain-text files>
//!
//! The directory holds LineBreakTest.txt, GraphemeBreakTest.txt, WordBreakTest.txt, SentenceBreakTest.txt,
//! NormalizationTest.txt and BidiCharacterTest.txt (from https://www.unicode.org/Public/<version>/ucd/).

use std::fs;
use webleaf::unicode::*;

fn cps(hex: &str) -> String {
    hex.split_whitespace()
        .map(|h| char::from_u32(u32::from_str_radix(h, 16).unwrap()).unwrap())
        .collect()
}

fn break_test(dir: &str, file: &str, actual: impl Fn(&str) -> Vec<usize>) {
    let (mut pass, mut total) = (0, 0);
    for line in fs::read_to_string(format!("{dir}/{file}")).unwrap().lines() {
        let data = line.split('#').next().unwrap().trim();
        if data.is_empty() {
            continue;
        }
        let (mut text, mut expected) = (String::new(), vec![]);
        for token in data.split_whitespace() {
            match token {
                "÷" if !text.is_empty() => expected.push(text.len()),
                "÷" | "×" => {}
                hex => text.push(char::from_u32(u32::from_str_radix(hex, 16).unwrap()).unwrap()),
            }
        }
        total += 1;
        pass += (actual(&text).into_iter().filter(|&o| o != 0).collect::<Vec<_>>() == expected) as usize;
    }
    println!("{:<28} {file:<22} {pass}/{total}", "ICU4X");
}

fn main() {
    let dir = std::env::args().nth(1).expect("usage: ucd_report <directory>");
    break_test(&dir, "LineBreakTest.txt", |t| {
        line_breaks(t, LineBreakOptions::default())
            .iter()
            .map(|b| b.offset)
            .collect()
    });
    break_test(&dir, "GraphemeBreakTest.txt", grapheme_boundaries);
    break_test(&dir, "WordBreakTest.txt", |t| {
        word_boundaries(t).iter().map(|b| b.offset).collect()
    });
    break_test(&dir, "SentenceBreakTest.txt", sentence_boundaries);

    let (mut pass, mut total) = (0, 0);
    for line in fs::read_to_string(format!("{dir}/NormalizationTest.txt"))
        .unwrap()
        .lines()
    {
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
            && c.iter().all(|x| n(x, Nfkc) == c[3] && n(x, Nfkd) == c[4]);
        total += 1;
        pass += ok as usize;
    }
    println!("{:<28} {:<22} {pass}/{total}", "ICU4X", "NormalizationTest.txt");

    let (mut pass, mut total) = (0, 0);
    for line in fs::read_to_string(format!("{dir}/BidiCharacterTest.txt"))
        .unwrap()
        .lines()
    {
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
        let want: Vec<Option<u8>> = f[3].split_whitespace().map(|l| l.parse().ok()).collect();
        total += 1;
        let ok = bidi_paragraphs(&text, base).first().is_some_and(|p| {
            let got: Vec<u8> = text.char_indices().map(|(i, _)| p.levels[i]).collect();
            p.level == f[2].parse::<u8>().unwrap()
                && got.len() == want.len()
                && got.iter().zip(&want).all(|(g, w)| w.is_none_or(|w| *g == w))
        });
        pass += ok as usize;
    }
    println!("{:<28} {:<22} {pass}/{total}", "ICU4X", "BidiCharacterTest.txt");
}
