// SPDX-License-Identifier: LGPL-2.1-or-later
use textshape::{installed_family, Family, FontCascade, FontCascadeExt, FontDescription, FontList, FontSet};

fn description(family: &str) -> FontDescription {
    let mut desc = FontDescription::new();
    desc.set_size(20.0, 20.0);
    desc.set_families(&[Family::Named(family.into())]);
    desc
}

#[test]
fn generics_cover_latin_greek_and_cyrillic() {
    textshape::install();
    for (generic, family) in [
        ("sans-serif", "Noto Sans"),
        ("serif", "Noto Serif"),
        ("monospace", "Noto Sans Mono"),
    ] {
        let font = FontCascade::new(&description(generic));
        assert_eq!(font.primary_font().family, family);
        for c in ['a', 'Ω', 'Ж'] {
            let glyph = font.glyph(c).unwrap();
            assert_ne!(glyph.glyph, 0);
            assert_eq!(glyph.family, family);
        }
    }
}

#[test]
fn source_order_is_preserved_across_live_cascades() {
    textshape::install();
    let desc = description("Noto Sans Devanagari");
    let mut before = FontList::empty();
    before.add_bytes(include_bytes!("data/Ahem.ttf"));
    before.add_bundled();
    let mut after = FontList::default();
    after.add_bytes(include_bytes!("data/Ahem.ttf"));
    let first = FontCascade::with_fonts(&desc, &before);
    let second = FontCascade::with_fonts(&desc, &after);
    for c in ['A', 'B', 'X'] {
        assert_eq!(first.glyph(c).unwrap().family, "Ahem");
        assert_eq!(second.glyph(c).unwrap().family, "Noto Sans");
    }
    // Compare the exact FreeType advances, including fixed-point rounding.
    let ahem = FontCascade::new(&description("Ahem"));
    assert_eq!(first.width("ABC").to_bits(), ahem.width("ABC").to_bits());
    assert_ne!(second.width("ABC"), first.width("ABC"));
}

#[test]
fn retained_cascades_resolve_new_ranges_after_nested_switches() {
    textshape::install();
    let mut desc = description("Noto Sans Devanagari");
    desc.set_families(&[
        Family::Named("Noto Sans Devanagari".into()),
        Family::Named("Inter".into()),
        Family::Named("Noto Serif".into()),
        Family::Named("Noto Sans Hebrew".into()),
    ]);
    let mut list = FontList::default();
    list.add_bytes(include_bytes!(
        "../../webleaf/tests/data/fonts/Inter.var.subset.ttf"
    ));
    let with_inter = FontSet::new(&list);
    let bundled = FontCascade::new(&desc);
    assert_eq!(bundled.primary_font().family, "Noto Sans Devanagari");
    let custom = with_inter.run(|| {
        let custom = FontCascade::new(&desc);
        assert_eq!(custom.primary_font().family, "Noto Sans Devanagari");
        // Both cascades have resolved only their first family. The next
        // range tests a cached miss in one set and a hit in the other.
        assert_eq!(bundled.glyph('a').unwrap().family, "Noto Serif");
        assert_eq!(custom.glyph('a').unwrap().family, "Inter");
        custom
    });
    for cascade in [&custom, &bundled] {
        assert_eq!(cascade.glyph('ש').unwrap().family, "Noto Sans Hebrew");
        assert_eq!(cascade.glyph('漢').unwrap().family, "Noto Sans CJK SC");
    }
}

#[test]
fn empty_and_invalid_sources_do_not_leak_the_default_set() {
    textshape::install();
    let mut list = FontList::empty();
    let empty = FontSet::new(&list);
    list.add_bytes(b"bad font");
    let invalid = FontSet::new(&list);
    list.add_bytes(include_bytes!("data/Ahem.ttf"));
    let named = FontSet::new(&list);
    named.run(|| {
        assert_eq!(installed_family("Ahem").as_deref(), Some("Ahem"));
        for other in [&empty, &invalid] {
            other.run(|| {
                assert_eq!(installed_family("Noto Sans"), None);
                assert_eq!(installed_family("Ahem"), None);
            });
            assert_eq!(installed_family("Ahem").as_deref(), Some("Ahem"));
        }
        assert_eq!(installed_family("Noto Sans"), None);
    });
    assert_eq!(installed_family("Noto Sans").as_deref(), Some("Noto Sans"));
}
