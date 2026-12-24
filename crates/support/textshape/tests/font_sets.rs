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

/// The font of the desktop. No desktop font is set in a test, so it is the sans-serif font, never the default serif: a
/// page that asks for the system font (`font: caption`) must not look like body text.
#[test]
fn the_system_font_is_the_sans_serif_font() {
    textshape::install();
    for family in [
        Family::Generic("-webkit-system-ui".into()),
        Family::Named("system-ui".into()),
        Family::Named("sans".into()),
    ] {
        let mut desc = FontDescription::new();
        desc.set_size(20.0, 20.0);
        // The next family shows a system font that was not found.
        desc.set_families(&[family.clone(), Family::Named("Poppins".into())]);
        assert_eq!(FontCascade::new(&desc).primary_font().family, "Noto Sans", "{family:?}");
    }
}

/// The default font, and `serif`, have the vertical metrics of Times that the CSS tests are made with. A taller default
/// font moves every image and inline-block in a default-font line down (WPT `inline-replaced-height-002`), a deeper one
/// makes a line box under an inline image taller (`margin-em-inherit-001`, 40px: 100 + 10 = 110px), and a line gap
/// outside the ascent and descent makes the line taller than an inline background (`inline-formatting-context-002`).
#[test]
fn the_default_serif_has_the_vertical_metrics_of_times() {
    textshape::install();
    for family in [
        Family::Generic("-webkit-standard".into()),
        Family::Generic("-webkit-serif".into()),
        Family::Named("serif".into()),
    ] {
        for (size, ascent, descent) in [(16.0, 14.0, 4.0), (28.0, 25.0, 7.0), (40.0, 36.0, 10.0)] {
            let mut desc = FontDescription::new();
            desc.set_size(size, size);
            desc.set_families(&[family.clone()]);
            let font = FontCascade::new(&desc).primary_font();
            assert_eq!(font.family, "Noto Serif", "{family:?}");
            assert_eq!(
                (font.ascent, font.descent, font.line_spacing),
                (ascent, descent, ascent + descent),
                "{family:?} at {size}px"
            );
        }
    }
}

/// Naming the family gives the metrics of the font file, whichever of the two is asked for first: the caches keep the
/// default serif and the named face apart.
#[test]
fn a_named_noto_serif_keeps_its_own_metrics() {
    textshape::install();
    let metrics = |family: &str| {
        let font = FontCascade::new(&description(family)).primary_font();
        assert_eq!(font.family, "Noto Serif");
        (font.ascent, font.descent)
    };
    for _ in 0..2 {
        assert_eq!(metrics("serif"), (18.0, 5.0));
        assert_eq!(metrics("Noto Serif"), (21.0, 6.0));
    }
}

/// Another face that answers `serif`, here the only font a host supplies, keeps its own metrics too.
#[test]
fn a_host_font_for_serif_keeps_its_own_metrics() {
    textshape::install();
    let mut list = FontList::empty();
    list.add_bytes(include_bytes!("data/Ahem.ttf"));
    FontSet::new(&list).run(|| {
        let font = FontCascade::new(&description("serif")).primary_font();
        assert_eq!(font.family, "Ahem");
        assert_eq!((font.ascent, font.descent), (16.0, 4.0));
    });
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

/// A digit of Noto Sans Mono is 0.6em wide. An error of any size matters: layout rounds a width up to the next 1/64px, so
/// the text would no longer be as wide as `1ch`.
#[test]
fn text_widths_have_no_rounding_error() {
    textshape::install();
    for (size, width) in [(10.0, 6.0), (15.0, 9.0), (20.0, 12.0), (35.0, 21.0)] {
        let mut desc = FontDescription::new();
        desc.set_size(size, size);
        desc.set_families(&[Family::Generic("monospace".into())]);
        let font = FontCascade::new(&desc);
        assert_eq!(font.width("1"), width, "at {size}px");
        assert_eq!(font.width("12345678"), 8.0 * width, "at {size}px");
    }
}

/// `font-kerning` is not part of what the engine chooses fonts by, but it changes the width of a text. The widths of
/// two live cascades that differ only in it must not mix, whichever is measured first (WebKit bug 160251).
#[test]
fn cascades_that_differ_only_in_kerning_share_no_widths() {
    textshape::install();
    let font = |kerning| {
        let mut desc = description("serif");
        desc.set_kerning(kerning);
        FontCascade::new(&desc)
    };
    let (kerned, unkerned, auto) = (font(Some(true)), font(Some(false)), font(None));
    for text in ["AVAVA", "To"] {
        let width = kerned.width(text);
        assert!(width < unkerned.width(text), "{text}: {width} and {}", unkerned.width(text));
        assert_eq!(auto.width(text), width, "{text}");
        assert_eq!(kerned.width(text), width, "{text}");
    }
}
