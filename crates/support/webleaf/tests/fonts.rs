//! Fontations against FreeType. Each `*.freetype.txt` in tests/data/fonts/ is what `compare/freetype_dump.cpp` printed
//! for one font, face and variation instance (FreeType 2.13.2: units per em, header metrics, the character map, and for
//! every glyph its advance and a hash of its unhinted outline); the test prints the same from `webleaf::fonts` and the
//! two must be identical.
#![cfg(feature = "fonts")]

#[path = "common/font_dump.rs"]
mod font_dump;

use webleaf::fonts::{Font, PathCommand};

fn fixture(name: &str) -> Vec<u8> {
    std::fs::read(format!("{}/tests/data/fonts/{name}", env!("CARGO_MANIFEST_DIR"))).unwrap()
}

#[test]
fn matches_freetype() {
    let dir = format!("{}/tests/data/fonts", env!("CARGO_MANIFEST_DIR"));
    let mut names: Vec<String> = std::fs::read_dir(&dir)
        .unwrap()
        .map(|e| e.unwrap().file_name().into_string().unwrap())
        .filter(|n| n.ends_with(".freetype.txt"))
        .collect();
    names.sort();
    assert!(names.len() >= 15);
    let mut glyphs = 0;
    for name in names {
        // <font file>.face<N>[.<axis><value>...].freetype.txt
        let stem = name.strip_suffix(".freetype.txt").unwrap();
        let (file, rest) = stem.split_once(".face").unwrap();
        let mut parts = rest.split('.');
        let face: u32 = parts.next().unwrap().parse().unwrap();
        let settings: Vec<(String, f32)> = parts.map(|p| (p[..4].to_string(), p[4..].parse().unwrap())).collect();
        let settings: Vec<(&str, f32)> = settings.iter().map(|(k, v)| (k.as_str(), *v)).collect();
        let data = fixture(file);
        let font = Font::new(&data, face).unwrap();
        let got = font_dump::dump(&font, &settings);
        let want = std::fs::read_to_string(format!("{dir}/{name}")).unwrap();
        for (i, (g, w)) in got.lines().zip(want.lines()).enumerate() {
            assert_eq!(g, w, "{name} line {i}");
        }
        assert_eq!(got.lines().count(), want.lines().count(), "{name}");
        glyphs += got.lines().count() - 1;
    }
    println!("glyphs compared with FreeType: {glyphs}");
}

#[test]
fn reads_the_basics() {
    let data = fixture("Ahem.ttf");
    let ahem = Font::new(&data, 0).unwrap();
    // Ahem: every glyph is a one em square or empty; the metrics are 0.8 above and 0.2 below the baseline.
    assert_eq!(ahem.units_per_em(), 1000);
    assert_eq!(ahem.horizontal_metrics(), Some((800, -200, 0)));
    let p = ahem.glyph_for_char('p').unwrap();
    assert_eq!(ahem.advance(p, &Default::default()), Some(1000.0));
    assert_eq!(
        ahem.outline(p, &Default::default())
            .iter()
            .filter(|c| matches!(c, PathCommand::LineTo(..)))
            .count(),
        3
    );
    assert_eq!(ahem.glyph_for_char('\u{10FFFF}'), None);
    assert_eq!(ahem.advance(ahem.glyph_count(), &Default::default()), None);
    assert!(ahem.axes().is_empty());

    let data = fixture("ahem.ttc");
    assert_eq!(Font::face_count(&data), 2);
    assert!(Font::new(&data, 1).is_ok());
    assert!(Font::new(&data, 2).is_err());
    assert_eq!(Font::face_count(b"not a font"), 0);
    assert!(Font::new(b"not a font", 0).is_err());
}

#[test]
fn variable_font_axes_move_glyphs() {
    let data = fixture("Inter.var.subset.ttf");
    let inter = Font::new(&data, 0).unwrap();
    let axes = inter.axes();
    let wght = axes.iter().find(|a| a.tag == "wght").expect("a weight axis");
    assert!(wght.min < wght.default && wght.default < wght.max);
    let glyph = inter.glyph_for_char('A').unwrap_or(1);
    let thin = inter.advance(glyph, &inter.variation(&[("wght", wght.min)])).unwrap();
    let black = inter.advance(glyph, &inter.variation(&[("wght", wght.max)])).unwrap();
    assert_ne!(thin, black);
    // A value outside the range is clamped to it.
    assert_eq!(
        inter.advance(glyph, &inter.variation(&[("wght", wght.max * 10.0)])),
        Some(black)
    );
}
