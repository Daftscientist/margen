//! Lists the lines of a break test file where ICU4X differs from the file (for investigating `ucd_report` numbers).
//!   cargo run -p webleaf --release --example ucd_fails -- <file> line|grapheme|word|sentence
use webleaf::unicode::*;

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    for line in std::fs::read_to_string(&args[0]).unwrap().lines() {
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
        let got: Vec<usize> = match args[1].as_str() {
            "line" => line_breaks(&text, LineBreakOptions::default())
                .iter()
                .map(|b| b.offset)
                .collect(),
            "grapheme" => grapheme_boundaries(&text),
            "word" => word_boundaries(&text).iter().map(|b| b.offset).collect(),
            _ => sentence_boundaries(&text),
        };
        let got: Vec<usize> = got.into_iter().filter(|&o| o != 0).collect();
        if got != expected {
            println!("{line}\n    ICU4X {got:?} expected {expected:?}");
        }
    }
}
