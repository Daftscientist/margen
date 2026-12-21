//! The Encoding Standard's index tables through WebKit's text decoders (`webdata::decode`) and through `encoding_rs`
//! (`webleaf::encoding`). Every case is one character's bytes in a legacy encoding and the character the standard says
//! they decode to, so a decoder that differs from the standard shows as mismatches.

use serde_json::Value;
use std::collections::BTreeMap;
use webdata::TextKind;
use webleaf::encoding::Encoding;

fn load(name: &str) -> Value {
    let path = format!(
        "{}/../../support/webleaf/tests/data/whatwg/{name}",
        env!("CARGO_MANIFEST_DIR")
    );
    serde_json::from_str(&std::fs::read_to_string(path).unwrap()).unwrap()
}

/// (encoding label, bytes, expected text), grouped under the family name the report prints.
type Cases = BTreeMap<&'static str, Vec<(String, Vec<u8>, String)>>;

fn code_point(index: &[Value], pointer: usize) -> Option<String> {
    index
        .get(pointer)?
        .as_u64()
        .map(|c| char::from_u32(c as u32).unwrap().to_string())
}

fn cases() -> Cases {
    let indexes = load("indexes.json");
    let mut cases = Cases::new();
    let mut add = |family: &'static str, label: &str, bytes: Vec<u8>, want: String| {
        cases.entry(family).or_default().push((label.to_string(), bytes, want));
    };
    for (name, index) in indexes.as_object().unwrap() {
        let index = index.as_array().unwrap();
        if index.len() == 128 {
            for (i, cp) in index.iter().enumerate() {
                if let Some(want) = cp.as_u64() {
                    add(
                        "single-byte",
                        name,
                        vec![0x80 + i as u8],
                        char::from_u32(want as u32).unwrap().to_string(),
                    );
                }
            }
        }
    }
    let jis0208 = indexes["jis0208"].as_array().unwrap();
    let jis0212 = indexes["jis0212"].as_array().unwrap();
    for lead in 0xA1..=0xFEu8 {
        for trail in 0xA1..=0xFEu8 {
            let p = (lead as usize - 0xA1) * 94 + trail as usize - 0xA1;
            if let Some(w) = code_point(jis0208, p) {
                add("EUC-JP", "euc-jp", vec![lead, trail], w);
            }
            if let Some(w) = code_point(jis0212, p) {
                add("EUC-JP", "euc-jp", vec![0x8F, lead, trail], w);
            }
        }
    }
    for lead in (0x81..=0x9Fu8).chain(0xE0..=0xFC) {
        for trail in (0x40..=0x7Eu8).chain(0x80..=0xFC) {
            let lo = if lead < 0xA0 { 0x81 } else { 0xC1 };
            let to = if trail < 0x7F { 0x40 } else { 0x41 };
            let p = (lead as usize - lo) * 188 + trail as usize - to;
            if !(8836..=10715).contains(&p) {
                if let Some(w) = code_point(jis0208, p) {
                    add("Shift_JIS", "shift_jis", vec![lead, trail], w);
                }
            }
        }
    }
    let euckr = indexes["euc-kr"].as_array().unwrap();
    for lead in 0x81..=0xFEu8 {
        for trail in 0x41..=0xFEu8 {
            if let Some(w) = code_point(euckr, (lead as usize - 0x81) * 190 + trail as usize - 0x41) {
                add("EUC-KR", "euc-kr", vec![lead, trail], w);
            }
        }
    }
    let gb = indexes["gb18030"].as_array().unwrap();
    for lead in 0x81..=0xFEu8 {
        for trail in (0x40..=0x7Eu8).chain(0x80..=0xFE) {
            let to = if trail < 0x7F { 0x40 } else { 0x41 };
            if let Some(w) = code_point(gb, (lead as usize - 0x81) * 190 + trail as usize - to) {
                add("GBK", "gbk", vec![lead, trail], w.clone());
                add("gb18030", "gb18030", vec![lead, trail], w);
            }
        }
    }
    let big5 = indexes["big5"].as_array().unwrap();
    for lead in 0x81..=0xFEu8 {
        for trail in (0x40..=0x7Eu8).chain(0xA1..=0xFE) {
            let to = if trail < 0x7F { 0x40 } else { 0x62 };
            let p = (lead as usize - 0x81) * 157 + trail as usize - to;
            let want = match p {
                1133 => Some("\u{CA}\u{304}".to_string()),
                1135 => Some("\u{CA}\u{30C}".to_string()),
                1164 => Some("\u{EA}\u{304}".to_string()),
                1166 => Some("\u{EA}\u{30C}".to_string()),
                _ => code_point(big5, p),
            };
            if let Some(w) = want {
                add("Big5", "big5", vec![lead, trail], w);
            }
        }
    }
    cases
}

#[test]
fn legacy_decoders_against_the_index_tables() {
    let mut report = vec![];
    let (mut total, mut webkit_wrong, mut rust_wrong) = (0, 0, 0);
    let mut wrong_labels: BTreeMap<String, usize> = BTreeMap::new();
    for (family, cases) in cases() {
        let (mut w, mut r) = (0, 0);
        for (label, bytes, want) in &cases {
            let webkit = webdata::decode(bytes, TextKind::PlainText, label).text;
            let rust = Encoding::for_label(label)
                .unwrap()
                .decode_without_bom_handling(bytes)
                .text
                .into_owned();
            if webkit != *want {
                w += 1;
                *wrong_labels.entry(label.clone()).or_default() += 1;
            }
            r += (rust != *want) as usize;
        }
        report.push((family, cases.len(), w, r));
        total += cases.len();
        webkit_wrong += w;
        rust_wrong += r;
    }
    for (family, n, w, r) in &report {
        println!("{family}: {n} cases, WebKit wrong {w}, encoding_rs wrong {r}");
    }
    for (label, n) in &wrong_labels {
        println!("  WebKit decodes {n} characters of {label} differently from the standard");
    }
    println!("total: {total} cases, WebKit wrong {webkit_wrong}, encoding_rs wrong {rust_wrong}");
    // The recorded result (docs/cut/leaf-components.md); the test fails if either number changes.
    assert_eq!((total, webkit_wrong, rust_wrong), (TOTAL, WEBKIT_WRONG, 0));
}

// The 128 are all of ISO-8859-16: WebKit has no converter for it and decodes everything to nothing
// (see `iso_8859_16_is_missing_from_webkit`).
const TOTAL: usize = 107991;
const WEBKIT_WRONG: usize = 128;

/// The one encoding of the standard that WebKit does not decode.
#[test]
fn iso_8859_16_is_missing_from_webkit() {
    // WebKit knows the name but has no converter for it (ICU has none), so everything decodes to nothing...
    let decoded = webdata::decode(b"A\xA1", TextKind::PlainText, "iso-8859-16");
    assert_eq!((decoded.text.as_str(), decoded.encoding.as_str()), ("", "ISO-8859-16"));
    // ...where the standard gives U+0104 for 0xA1.
    assert_eq!(
        Encoding::for_label("iso-8859-16")
            .unwrap()
            .decode_without_bom_handling(b"A\xA1")
            .text,
        "A\u{104}"
    );
}
