//! The binary codec, the JSON view and the layout text, on the hand-built test document of
//! `tests/common` (every column filled; see its header for the document).

mod common;
use common::*;
use docshot::*;

fn encoded(sections: Sections) -> Vec<u8> {
    document(sections).encode().expect("the test document is consistent")
}

#[test]
fn round_trip_gives_back_an_equal_snapshot() {
    for &(name, sections) in VARIANTS {
        let original = document(sections);
        let bytes = original.encode().unwrap();
        let back = Snapshot::decode(&bytes).unwrap_or_else(|e| panic!("{name}: {e}"));
        assert_eq!(back, original, "{name}: decoded snapshot differs");
        // Re-encoding the decoded snapshot gives the same bytes.
        assert_eq!(back.encode().unwrap(), bytes, "{name}: re-encoded bytes differ");
    }
}

#[test]
fn round_trip_keeps_every_kind_of_content() {
    let back = Snapshot::decode(&encoded(Sections::ALL)).unwrap();

    // Anonymous boxes have no node; pseudo-element values 0 to 6 are all present.
    assert!(back.boxes.node.contains(&NONE));
    let mut pseudos: Vec<u8> = back.boxes.pseudo.iter().map(|p| p.to_byte()).collect();
    pseudos.sort_unstable();
    pseudos.dedup();
    assert_eq!(pseudos, [0, 1, 2, 3, 4, 5, 6]);

    // Transforms and clips.
    assert_eq!(back.transforms.len(), 1);
    assert_eq!(back.clips.len(), 1);
    assert!(back.boxes.transform.contains(&0));
    assert!(back.boxes.clip.contains(&0));

    // Lines and right-to-left text runs.
    assert_eq!(back.lines.len(), 4);
    assert!(back.fragments.rtl.iter().any(|&r| r));
    assert!(back.fragments.rtl.iter().any(|&r| !r));

    // Styles with used values, and shared rows.
    assert!(back.styles.used.iter().any(|&u| u));
    assert!(back.styles.used.iter().any(|&u| !u));

    // All four image kinds, including one with no source.
    let kinds: Vec<u8> = back.images.kind.iter().map(|k| k.to_byte()).collect();
    assert_eq!(kinds, [0, 1, 1, 2, 3]);
    assert!(back.images.source.contains(&NONE));

    // Strings with quotes, backslashes, control characters and non-ASCII text come back unchanged.
    let note = back.strings.iter().find(|s| s.starts_with("say ")).expect("the note string");
    assert_eq!(note, "say \"hi\" \\ tab\there\nnew line\r\u{1}\u{1f}\u{7f} é 日本 🎉");
    assert!(back.strings.iter().any(|s| s == "שלום עולם"));

    // Every row can be read back through the row accessors.
    for row in 0..back.nodes.len() {
        assert!(back.nodes.get(row).is_some());
    }
    for row in 0..back.boxes.len() {
        assert!(back.boxes.get(row).is_some());
    }
    assert_eq!(back.styles.get(1).unwrap().len(), 4);
    assert!(back.fragments.get(back.fragments.len()).is_none());
}

#[test]
fn encoding_is_deterministic() {
    for &(name, sections) in VARIANTS {
        assert_eq!(encoded(sections), encoded(sections), "{name}");
    }
}

#[test]
fn bytes_follow_the_flatbuffers_layout() {
    let bytes = encoded(Sections::ALL);
    // The root offset comes first, the file identifier next, as in every FlatBuffer.
    assert_eq!(&bytes[4..8], b"MSNP");
    assert_eq!(bytes.len() % 4, 0);
    assert_eq!(read_version(&bytes), Ok(Version { major: 0, minor: 2 }));
}

#[test]
fn json_view_equals_the_view_of_the_decoded_bytes() {
    for &(name, sections) in VARIANTS {
        let original = document(sections);
        let bytes = original.encode().unwrap();
        assert_eq!(json_from_bytes(&bytes).unwrap(), original.to_json(), "{name}");
        assert_eq!(Snapshot::decode(&bytes).unwrap().to_json(), original.to_json(), "{name}");
    }
}

#[test]
fn json_is_strict_json() {
    for &(name, sections) in VARIANTS {
        let json = document(sections).to_json();
        check_json(&json).unwrap_or_else(|e| panic!("{name}: {e}\n{json}"));
    }
    // Floats that are not finite print as 0, never as the invalid tokens NaN or inf.
    let mut s = document(Sections::BOXES);
    s.boxes.border_box[1] = Rect::new(f32::NAN, f32::INFINITY, f32::NEG_INFINITY, -0.0);
    s.viewport.width = f32::NAN;
    check_json(&s.to_json()).unwrap();
}

#[test]
fn json_escapes_text() {
    let json = document(Sections::TREE).to_json();
    assert!(json.contains(r#"say \"hi\" \\ tab\there\nnew line\r\u0001\u001f"#), "{json}");
    assert!(json.contains("wörld"), "non-ASCII text stays as UTF-8");
}

#[test]
fn sections_decide_which_tables_exist() {
    let tree = document(Sections::TREE).to_json();
    assert!(tree.contains("\"nodes\":"));
    for table in ["\"boxes\":", "\"lines\":", "\"styles\":", "\"fragments\":", "\"images\":"] {
        assert!(!tree.contains(table), "tree only has {table}");
    }

    let boxes = document(Sections::BOXES).to_json();
    assert!(!boxes.contains("\"nodes\":"));
    assert!(boxes.contains("\"boxes\":"));
    assert!(!boxes.contains("\"styles\":") && !boxes.contains("\"fragments\":"));

    // Fewer sections give fewer bytes.
    let size = |s| encoded(s).len();
    assert!(size(Sections::NONE) < size(Sections::TREE));
    assert!(size(Sections::TREE) < size(Sections::TREE | Sections::BOXES));
    assert!(size(Sections::BOXES) < size(bits(2 | 4)));
    assert!(size(Sections::BOXES) < size(bits(2 | 8)));
    assert!(size(bits(15)) < size(Sections::ALL));
}

#[test]
fn sections_that_describe_boxes_bring_the_boxes_along() {
    let s = document(Sections::STYLES | Sections::FRAGMENTS);
    assert_eq!(s.sections, bits(2 | 4 | 8));
    assert!(!s.boxes.is_empty());
    assert_eq!(Sections::TREE.bits(), 1);
    assert_eq!(Sections::BOXES.bits(), 2);
    assert_eq!(Sections::STYLES.bits(), 4);
    assert_eq!(Sections::FRAGMENTS.bits(), 8);
    assert_eq!(Sections::IMAGES.bits(), 16);
    assert!(Sections::from_bits(32).is_none());
}

#[test]
fn version_and_viewport_survive() {
    for &(name, sections) in VARIANTS {
        let back = Snapshot::decode(&encoded(sections)).unwrap();
        assert_eq!(back.viewport, Viewport { width: 800.0, height: 600.0, device_pixel_ratio: 1.5 }, "{name}");
        assert_eq!(back.sections, sections.normalized(), "{name}");
    }
    let odd = Viewport { width: 1234.5, height: 0.25, device_pixel_ratio: 3.0 };
    let s = Snapshot::new(Sections::NONE, odd);
    assert_eq!(Snapshot::decode(&s.encode().unwrap()).unwrap().viewport, odd);
}

#[test]
fn empty_snapshot_round_trips() {
    let s = Snapshot::default();
    let back = Snapshot::decode(&s.encode().unwrap()).unwrap();
    assert_eq!(back, s);
    check_json(&back.to_json()).unwrap();
    assert_eq!(back.to_layout_text(), "");
}

#[test]
fn inconsistent_snapshots_are_not_encoded() {
    // Data in a section that is not captured.
    let mut s = document(Sections::TREE);
    s.boxes = document(Sections::BOXES).boxes;
    assert!(s.encode().is_err());

    // A reference to a row that does not exist.
    let mut s = document(Sections::BOXES);
    s.boxes.parent[2] = 99;
    assert!(s.validate().is_err());
    assert!(s.encode().is_err());

    // Columns of different lengths.
    let mut s = document(Sections::BOXES);
    s.boxes.node.pop();
    let message = s.encode().unwrap_err().to_string();
    assert!(message.contains("boxes."), "{message}");
}

#[test]
fn layout_text_matches_the_committed_text() {
    let golden = include_str!("data/layout-all.txt");
    assert_eq!(document(Sections::ALL).to_layout_text(), golden);
    // The text does not depend on what comes after the boxes: it is the same without images.
    assert_eq!(document(bits(15)).to_layout_text(), golden);
    // Without the text runs the lines of runs are missing; without boxes there is no text at all.
    assert!(!document(Sections::BOXES).to_layout_text().contains("text run"));
    assert_eq!(document(Sections::TREE).to_layout_text(), "");
}
