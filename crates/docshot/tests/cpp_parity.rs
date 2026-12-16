//! The Rust codec against the engine's C++ codec (format 0.1, `SnapshotSerialize.cpp`).
//!
//! `tests/data/cpp/` holds what the C++ codec produced from the Rust-written test documents (see
//! `tests/data/README.md`). The tests here check that Rust and C++ read each other's files and
//! agree character for character and byte for byte, so snapshots written by the engine stay
//! readable and tools can switch between the two without noticing.
//!
//! The C++ codec predates the `images` table: it ignores that table, so the variant that has
//! images is compared without them.

mod common;
use common::*;
use docshot::*;

fn fixture(name: &str, extension: &str) -> Vec<u8> {
    let path = format!("{}/tests/data/cpp/{name}.{extension}", env!("CARGO_MANIFEST_DIR"));
    std::fs::read(&path).unwrap_or_else(|e| panic!("{path}: {e}"))
}

fn text_fixture(name: &str, extension: &str) -> String {
    String::from_utf8(fixture(name, extension)).expect("UTF-8 fixture")
}

/// Variants whose content format 0.1 can hold completely.
fn without_images() -> impl Iterator<Item = &'static (&'static str, Sections)> {
    VARIANTS.iter().filter(|(_, s)| !s.contains(Sections::IMAGES))
}

#[test]
fn the_c_plus_plus_encoder_writes_the_same_bytes() {
    for (name, sections) in without_images() {
        let ours = document(*sections).encode().unwrap();
        let theirs = fixture(name, "msnap");
        assert_eq!(ours, theirs, "{name}: Rust and C++ encode the same snapshot differently");
    }
}

#[test]
fn the_c_plus_plus_json_is_character_for_character_ours() {
    for (name, sections) in without_images() {
        let decoded = Snapshot::decode(&fixture(name, "msnap")).unwrap();
        assert_eq!(decoded.to_json(), text_fixture(name, "json"), "{name}");
        assert_eq!(document(*sections).to_json(), text_fixture(name, "json"), "{name}");
    }
}

#[test]
fn the_c_plus_plus_layout_text_is_character_for_character_ours() {
    for &(name, sections) in VARIANTS {
        assert_eq!(document(sections).to_layout_text(), text_fixture(name, "txt"), "{name}");
    }
}

#[test]
fn files_written_by_the_c_plus_plus_encoder_decode_here() {
    for &(name, sections) in VARIANTS {
        let mut expected = document(sections);
        // The C++ codec drops the images table.
        expected.images = Images::default();
        let decoded = Snapshot::decode(&fixture(name, "msnap")).unwrap_or_else(|e| panic!("{name}: {e}"));
        assert_eq!(decoded, expected, "{name}");
    }
}

#[test]
fn format_versions_are_checked_like_the_format_says() {
    // The same snapshot written by the C++ encoder with different version numbers in its header.
    let one = fixture("version-0.1", "msnap");
    assert_eq!(read_version(&one), Ok(Version { major: 0, minor: 1 }));
    let snapshot = Snapshot::decode(&one).expect("format 0.1 is the engine's own format and stays readable");
    assert_eq!(snapshot.sections, Sections::TREE);

    for (name, found) in [("version-0.3", Version { major: 0, minor: 3 }), ("version-1.0", Version { major: 1, minor: 0 })] {
        let bytes = fixture(name, "msnap");
        assert_eq!(read_version(&bytes), Ok(found));
        match Snapshot::decode(&bytes) {
            Err(DecodeError::UnsupportedVersion { found: got }) => assert_eq!(got, found),
            other => panic!("{name}: expected UnsupportedVersion, got {other:?}"),
        }
    }
}
