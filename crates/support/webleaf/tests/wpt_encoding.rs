//! The Encoding Standard's own data (its labels table and the index tables the legacy decoders are defined by) run
//! against `encoding_rs` through `webleaf::encoding`. WPT's encoding tests are generated from the same tables.
#![cfg(feature = "encoding")]

use serde_json::Value;
use webleaf::encoding::Encoding;

fn load(name: &str) -> Value {
    let path = format!("{}/tests/data/whatwg/{name}", env!("CARGO_MANIFEST_DIR"));
    serde_json::from_str(&std::fs::read_to_string(path).unwrap()).unwrap()
}

/// Every label of the standard's table finds its encoding, in any case and with surrounding whitespace.
#[test]
fn labels() {
    let table = load("encodings.json");
    let (mut checked, mut names) = (0, 0);
    for group in table.as_array().unwrap() {
        for e in group["encodings"].as_array().unwrap() {
            let name = e["name"].as_str().unwrap();
            names += 1;
            for label in e["labels"].as_array().unwrap() {
                let label = label.as_str().unwrap();
                for variant in [label.to_string(), label.to_uppercase(), format!(" \t{label}\n")] {
                    let found = Encoding::for_label(&variant).unwrap_or_else(|| panic!("no encoding for {variant:?}"));
                    assert_eq!(found.name(), name, "label {variant:?}");
                    checked += 1;
                }
            }
        }
    }
    assert_eq!(names, 40);
    assert!(Encoding::for_label("utf-7").is_none());
    assert!(Encoding::for_label("").is_none());
    println!("labels: {checked} checked");
}

/// Names `all_encoding_names` lists are exactly the standard's.
#[test]
fn encoding_names() {
    let table = load("encodings.json");
    let mut spec: Vec<&str> = table
        .as_array()
        .unwrap()
        .iter()
        .flat_map(|g| {
            g["encodings"]
                .as_array()
                .unwrap()
                .iter()
                .map(|e| e["name"].as_str().unwrap())
        })
        .collect();
    let mut ours = webleaf::encoding::all_encoding_names();
    spec.sort();
    ours.sort();
    assert_eq!(spec, ours);
}

/// The index of a single-byte encoding gives the code point of bytes 0x80..=0xFF; ASCII is the identity.
#[test]
fn single_byte_indexes() {
    let indexes = load("indexes.json");
    let mut checked = 0;
    for (name, index) in indexes.as_object().unwrap() {
        if index.as_array().unwrap().len() != 128 {
            continue;
        }
        let encoding = Encoding::for_label(name).unwrap_or_else(|| panic!("no encoding for {name}"));
        for (i, cp) in index.as_array().unwrap().iter().enumerate() {
            let byte = 0x80 + i as u8;
            let got = encoding.decode_without_bom_handling(&[byte]).text.into_owned();
            let want = cp
                .as_u64()
                .map(|c| char::from_u32(c as u32).unwrap().to_string())
                .unwrap_or("\u{FFFD}".into());
            assert_eq!(got, want, "{name} byte {byte:#04x}");
            checked += 1;
        }
        let ascii: Vec<u8> = (0..0x80).collect();
        let got = encoding.decode_without_bom_handling(&ascii).text.into_owned();
        assert_eq!(got.as_bytes(), &ascii[..], "{name} ASCII");
        // Encoding a decoded character gives back bytes that decode to it (mapped characters only).
        for (i, cp) in index.as_array().unwrap().iter().enumerate() {
            let Some(cp) = cp.as_u64() else { continue }; // an unassigned byte decodes to U+FFFD
            let c = char::from_u32(cp as u32).unwrap();
            let text = c.to_string();
            let (bytes, _) = encoding.encode(&text);
            let back = encoding.decode_without_bom_handling(&bytes).text.into_owned();
            assert_eq!(back, text, "{name} round trip of {c:?} (byte {:#04x})", 0x80 + i);
        }
    }
    println!("single-byte index entries checked: {checked}");
}

fn decode_pair(encoding: &str, bytes: &[u8]) -> String {
    Encoding::for_label(encoding)
        .unwrap()
        .decode_without_bom_handling(bytes)
        .text
        .into_owned()
}

fn cp_string(index: &[Value], pointer: usize) -> Option<String> {
    index
        .get(pointer)?
        .as_u64()
        .map(|c| char::from_u32(c as u32).unwrap().to_string())
}

/// EUC-JP: JIS X 0208 two-byte codes, and JIS X 0212 behind 0x8F.
#[test]
fn euc_jp() {
    let indexes = load("indexes.json");
    let (jis0208, jis0212) = (
        indexes["jis0208"].as_array().unwrap(),
        indexes["jis0212"].as_array().unwrap(),
    );
    let mut checked = 0;
    for lead in 0xA1..=0xFEu8 {
        for trail in 0xA1..=0xFEu8 {
            let pointer = (lead as usize - 0xA1) * 94 + trail as usize - 0xA1;
            if let Some(want) = cp_string(jis0208, pointer) {
                assert_eq!(
                    decode_pair("euc-jp", &[lead, trail]),
                    want,
                    "EUC-JP {lead:#x} {trail:#x}"
                );
                checked += 1;
            }
            if let Some(want) = cp_string(jis0212, pointer) {
                assert_eq!(
                    decode_pair("euc-jp", &[0x8F, lead, trail]),
                    want,
                    "EUC-JP 8F {lead:#x} {trail:#x}"
                );
                checked += 1;
            }
        }
    }
    println!("EUC-JP index entries checked: {checked}");
}

/// Shift_JIS: JIS X 0208 behind lead bytes 0x81..=0x9F and 0xE0..=0xFC; pointers 8836..=10715 are user-defined.
#[test]
fn shift_jis() {
    let indexes = load("indexes.json");
    let jis0208 = indexes["jis0208"].as_array().unwrap();
    let mut checked = 0;
    for lead in (0x81..=0x9Fu8).chain(0xE0..=0xFC) {
        for trail in (0x40..=0x7Eu8).chain(0x80..=0xFC) {
            let lead_offset = if lead < 0xA0 { 0x81 } else { 0xC1 };
            let trail_offset = if trail < 0x7F { 0x40 } else { 0x41 };
            let pointer = (lead as usize - lead_offset) * 188 + trail as usize - trail_offset;
            let want = if (8836..=10715).contains(&pointer) {
                Some(char::from_u32(0xE000 - 8836 + pointer as u32).unwrap().to_string())
            } else {
                cp_string(jis0208, pointer)
            };
            if let Some(want) = want {
                assert_eq!(
                    decode_pair("shift_jis", &[lead, trail]),
                    want,
                    "Shift_JIS {lead:#x} {trail:#x}"
                );
                checked += 1;
            }
        }
    }
    println!("Shift_JIS index entries checked: {checked}");
}

/// EUC-KR: the KS X 1001 index.
#[test]
fn euc_kr() {
    let indexes = load("indexes.json");
    let index = indexes["euc-kr"].as_array().unwrap();
    let mut checked = 0;
    for lead in 0x81..=0xFEu8 {
        for trail in 0x41..=0xFEu8 {
            let pointer = (lead as usize - 0x81) * 190 + trail as usize - 0x41;
            if let Some(want) = cp_string(index, pointer) {
                assert_eq!(
                    decode_pair("euc-kr", &[lead, trail]),
                    want,
                    "EUC-KR {lead:#x} {trail:#x}"
                );
                checked += 1;
            }
        }
    }
    println!("EUC-KR index entries checked: {checked}");
}

/// GBK and gb18030: the two-byte index, shared by both.
#[test]
fn gbk_and_gb18030_two_byte() {
    let indexes = load("indexes.json");
    let index = indexes["gb18030"].as_array().unwrap();
    let mut checked = 0;
    for lead in 0x81..=0xFEu8 {
        for trail in (0x40..=0x7Eu8).chain(0x80..=0xFE) {
            let offset = if trail < 0x7F { 0x40 } else { 0x41 };
            let pointer = (lead as usize - 0x81) * 190 + trail as usize - offset;
            if let Some(want) = cp_string(index, pointer) {
                for label in ["gbk", "gb18030"] {
                    assert_eq!(decode_pair(label, &[lead, trail]), want, "{label} {lead:#x} {trail:#x}");
                    checked += 1;
                }
            }
        }
    }
    println!("GBK/gb18030 index entries checked: {checked}");
}

/// gb18030 four-byte codes: the ranges table maps a pointer to the first code point of a run.
#[test]
fn gb18030_four_byte() {
    let indexes = load("indexes.json");
    let ranges: Vec<(u32, u32)> = indexes["gb18030-ranges"]
        .as_array()
        .unwrap()
        .iter()
        .map(|r| (r[0].as_u64().unwrap() as u32, r[1].as_u64().unwrap() as u32))
        .collect();
    let mut checked = 0;
    for (i, &(pointer, cp)) in ranges.iter().enumerate() {
        // A run lasts until the next one starts, the last BMP run until U+FFFF, and the final run until U+10FFFF.
        let end = match ranges.get(i + 1) {
            Some(next) if next.0 < 189000 => next.0,
            Some(_) => pointer + (0xFFFF - cp) + 1,
            None => pointer + (0x10FFFF - cp) + 1,
        };
        // The first, a middle and the last code of the run (a run may cover thousands of code points).
        for step in [0, (end - pointer) / 2, end - pointer - 1] {
            let (pointer, cp) = (pointer + step, cp + step);
            let Some(ch) = char::from_u32(cp) else { continue };
            let b4 = pointer % 10;
            let b3 = (pointer / 10) % 126;
            let b2 = (pointer / 1260) % 10;
            let b1 = pointer / 12600;
            let bytes = [
                (b1 + 0x81) as u8,
                (b2 + 0x30) as u8,
                (b3 + 0x81) as u8,
                (b4 + 0x30) as u8,
            ];
            assert_eq!(decode_pair("gb18030", &bytes), ch.to_string(), "gb18030 {bytes:02x?}");
            checked += 1;
        }
    }
    // Code points above the BMP are the standard's last range: pointer 189000 is U+10000.
    assert_eq!(decode_pair("gb18030", &[0x90, 0x30, 0x81, 0x30]), "\u{10000}");
    println!("gb18030 four-byte codes checked: {checked}");
}

/// Big5, including the four pointers that give two code points.
#[test]
fn big5() {
    let indexes = load("indexes.json");
    let index = indexes["big5"].as_array().unwrap();
    let mut checked = 0;
    for lead in 0x81..=0xFEu8 {
        for trail in (0x40..=0x7Eu8).chain(0xA1..=0xFE) {
            let offset = if trail < 0x7F { 0x40 } else { 0x62 };
            let pointer = (lead as usize - 0x81) * 157 + trail as usize - offset;
            let want = match pointer {
                1133 => Some("\u{00CA}\u{0304}".to_string()),
                1135 => Some("\u{00CA}\u{030C}".to_string()),
                1164 => Some("\u{00EA}\u{0304}".to_string()),
                1166 => Some("\u{00EA}\u{030C}".to_string()),
                _ => cp_string(index, pointer),
            };
            if let Some(want) = want {
                assert_eq!(decode_pair("big5", &[lead, trail]), want, "Big5 {lead:#x} {trail:#x}");
                checked += 1;
            }
        }
    }
    println!("Big5 index entries checked: {checked}");
}

/// Malformed input becomes U+FFFD by the standard's rules (the "maximal subpart" practice for UTF-8).
#[test]
fn malformed_input() {
    let utf8 = Encoding::UTF_8;
    let cases: &[(&[u8], &str)] = &[
        (b"\xE2\x82", "\u{FFFD}"),
        (b"\xE2\x82X", "\u{FFFD}X"),
        (b"\xF0\x80\x80\x80", "\u{FFFD}\u{FFFD}\u{FFFD}\u{FFFD}"),
        (b"\xC0\xAF", "\u{FFFD}\u{FFFD}"),
        (b"\xED\xA0\x80", "\u{FFFD}\u{FFFD}\u{FFFD}"),
        (b"\xFF", "\u{FFFD}"),
        (b"a\xF4\x90\x80\x80b", "a\u{FFFD}\u{FFFD}\u{FFFD}\u{FFFD}b"),
    ];
    for (bytes, want) in cases {
        let got = utf8.decode_without_bom_handling(bytes);
        assert_eq!(got.text, *want, "{bytes:02x?}");
        assert!(got.had_errors);
    }
    // A byte order mark overrides the encoding that was asked for, and is not part of the text.
    let d = Encoding::for_label("windows-1252").unwrap().decode(b"\xEF\xBB\xBFhi");
    assert_eq!((d.text.as_ref(), d.encoding.name()), ("hi", "UTF-8"));
    let d = utf8.decode(b"\xFF\xFEh\x00i\x00");
    assert_eq!((d.text.as_ref(), d.encoding.name()), ("hi", "UTF-16LE"));
    // Encoding what a legacy encoding cannot hold gives a numeric character reference.
    let (bytes, _) = Encoding::for_label("windows-1252")
        .unwrap()
        .encode("caf\u{E9} \u{2603}");
    assert_eq!(&*bytes, b"caf\xE9 &#9731;");
    // The UTF-16 encodings encode as UTF-8.
    let (bytes, used) = Encoding::for_label("utf-16le").unwrap().encode("hi");
    assert_eq!((&*bytes, used.name()), (&b"hi"[..], "UTF-8"));
}
