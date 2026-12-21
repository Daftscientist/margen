//! Describing font files: a minimal OpenType file built here is found in a directory and described from its tables.

use std::path::PathBuf;

use margen_host_std::fonts::SystemFonts;
use margen_platform::{FontStyle, Fonts};

/// A font file with a `name` table (family `family`, Windows English) and an `OS/2` table.
fn font_file(family: &str, weight: u16, width_class: u16, selection: u16) -> Vec<u8> {
    let encoded: Vec<u8> = family.encode_utf16().flat_map(u16::to_be_bytes).collect();
    let mut name = Vec::new();
    for value in [0u16, 1, 18, 3, 1, 0x0409, 1, encoded.len() as u16, 0] {
        name.extend_from_slice(&value.to_be_bytes());
    }
    name.extend_from_slice(&encoded);
    let mut os2 = vec![0u8; 78];
    os2[4..6].copy_from_slice(&weight.to_be_bytes());
    os2[6..8].copy_from_slice(&width_class.to_be_bytes());
    os2[62..64].copy_from_slice(&selection.to_be_bytes());

    let tables = [(*b"OS/2", os2), (*b"name", name)];
    let mut file = Vec::new();
    file.extend_from_slice(&0x0001_0000u32.to_be_bytes());
    file.extend_from_slice(&(tables.len() as u16).to_be_bytes());
    file.extend_from_slice(&[0; 6]);
    let mut offset = 12 + 16 * tables.len();
    let mut bodies = Vec::new();
    for (tag, body) in &tables {
        file.extend_from_slice(tag);
        file.extend_from_slice(&0u32.to_be_bytes());
        file.extend_from_slice(&(offset as u32).to_be_bytes());
        file.extend_from_slice(&(body.len() as u32).to_be_bytes());
        offset += body.len();
        bodies.extend_from_slice(body);
    }
    file.extend_from_slice(&bodies);
    file
}

fn scratch_dir(name: &str) -> PathBuf {
    let dir = std::env::temp_dir().join(format!("margen-host-std-{name}-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    std::fs::create_dir_all(dir.join("nested")).unwrap();
    dir
}

#[test]
fn faces_are_described_from_their_tables() {
    let dir = scratch_dir("fonts");
    std::fs::write(dir.join("Regular.ttf"), font_file("Test Sans", 400, 5, 0)).unwrap();
    std::fs::write(dir.join("nested/BoldItalic.OTF"), font_file("Test Sans", 700, 3, 1)).unwrap();
    std::fs::write(dir.join("nested/Oblique.ttf"), font_file("Test Mono", 300, 5, 1 << 9)).unwrap();
    std::fs::write(dir.join("notes.txt"), "not a font").unwrap();
    std::fs::write(dir.join("broken.ttf"), "not a font either").unwrap();

    let fonts = SystemFonts::with_directories(vec![dir.clone()]);
    let mut faces = fonts.faces();
    faces.sort_by_key(|face| face.locator.clone());
    let summary: Vec<_> = faces.iter().map(|f| (f.family.as_str(), f.weight, f.stretch, f.style)).collect();
    assert_eq!(
        summary,
        // Sorted by path: Regular.ttf, then nested/BoldItalic.OTF and nested/Oblique.ttf.
        [
            ("Test Sans", 400, 100, FontStyle::Normal),
            ("Test Sans", 700, 75, FontStyle::Italic),
            ("Test Mono", 300, 100, FontStyle::Oblique),
        ]
    );
    let data = fonts.load(&faces[0]).unwrap();
    assert_eq!(data.bytes(), font_file("Test Sans", 400, 5, 0).as_slice());
    std::fs::remove_dir_all(dir).unwrap();
}

#[test]
fn the_system_fonts_can_be_listed() {
    // What a machine has installed varies (a CI image may have none); listing must work and describe sanely.
    for face in margen_platform::fonts::faces() {
        assert!(!face.family.is_empty());
        assert!((1..=1000).contains(&face.weight));
    }
}
