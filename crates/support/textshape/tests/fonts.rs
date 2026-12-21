//! The font backend over real fonts: the two fonts in tests/data, installed through a private fontconfig
//! configuration so that no system font takes part. Ahem's glyphs are boxes one em wide (an em of 1000 units, ascent
//! 800, descent 200), so its widths are exact; Noto Sans Devanagari has the Devanagari script and no Latin letters,
//! so it is the fallback font for Devanagari text and needs HarfBuzz to form its conjuncts.

use std::path::PathBuf;
use std::sync::OnceLock;
use textshape::{installed_family, Family, FontCascade, FontDescription, Shaper};

const AHEM: &str = "Ahem";
const DEVANAGARI: &str = "Noto Sans Devanagari";
/// नमस्ते ("namaste"): na, ma, the conjunct sa + virama + ta, and the vowel sign e. Six UTF-16 code units.
const NAMASTE: &str = "\u{928}\u{92E}\u{938}\u{94D}\u{924}\u{947}";

/// Point fontconfig at a configuration that lists only this crate's test fonts, before the first font lookup of the
/// test process (the font cache reads the configuration once, when it is created).
fn private_fonts() {
    textshape::install();
    static CONFIG: OnceLock<PathBuf> = OnceLock::new();
    CONFIG.get_or_init(|| {
        let fonts = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("tests/data");
        let dir = std::env::temp_dir().join(format!("textshape-fonts-{}", std::process::id()));
        std::fs::create_dir_all(&dir).expect("create the fontconfig directory");
        let config = dir.join("fonts.conf");
        let text = format!(
            "<?xml version=\"1.0\"?>\n<!DOCTYPE fontconfig SYSTEM \"fonts.dtd\">\n<fontconfig>\n  <dir>{}</dir>\n  <cachedir>{}</cachedir>\n</fontconfig>\n",
            fonts.display(),
            dir.join("cache").display()
        );
        std::fs::write(&config, text).expect("write fonts.conf");
        std::env::set_var("FONTCONFIG_FILE", &config);
        config
    });
}

fn cascade(families: &[&str], size: f32) -> FontCascade {
    private_fonts();
    let mut description = FontDescription::new();
    description.set_families(&families.iter().map(|f| Family::Named(f.to_string())).collect::<Vec<_>>());
    description.set_size(size, size);
    FontCascade::new(&description)
}

fn close(actual: f32, expected: f32) -> bool {
    (actual - expected).abs() <= 0.01
}

#[test]
fn families_are_matched_against_the_installed_fonts() {
    private_fonts();
    assert_eq!(installed_family("Ahem").as_deref(), Some(AHEM));
    // Family names match case-insensitively; the answer is spelled as the font spells it.
    assert_eq!(installed_family("ahem").as_deref(), Some(AHEM));
    assert_eq!(installed_family("NOTO SANS DEVANAGARI").as_deref(), Some(DEVANAGARI));
    // A family that is not installed finds nothing, rather than whatever font fontconfig would substitute.
    assert_eq!(installed_family("No Such Family"), None);
}

#[test]
fn the_primary_font_is_the_first_installed_family_of_the_list() {
    let font = cascade(&["No Such Family", AHEM, DEVANAGARI], 20.0).primary_font();
    assert_eq!(font.family, AHEM);
    assert_eq!(font.size, 20.0);
    assert_eq!(font.units_per_em, 1000);
    // Ahem: ascent 0.8 em, descent 0.2 em, no line gap; every glyph, the space too, is one em wide.
    assert!(close(font.ascent, 16.0), "{font:?}");
    assert!(close(font.descent, 4.0), "{font:?}");
    assert!(close(font.line_spacing, 20.0), "{font:?}");
    assert!(close(font.space_width, 20.0), "{font:?}");

    assert_eq!(cascade(&[DEVANAGARI, AHEM], 20.0).primary_font().family, DEVANAGARI);
}

#[test]
fn glyphs_come_from_the_first_font_that_has_them_and_then_from_system_fallback() {
    // Both fonts in the list: Latin letters are not in the Devanagari font, so they come from Ahem, the second family.
    let both = cascade(&[DEVANAGARI, AHEM], 20.0);
    let a = both.glyph('A').expect("A has a glyph");
    assert_eq!(a.family, AHEM);
    assert_ne!(a.glyph, 0);
    let na = both.glyph('\u{928}').expect("na has a glyph");
    assert_eq!(na.family, DEVANAGARI);
    assert_ne!(na.glyph, 0);

    // Only Ahem in the list: fontconfig supplies the Devanagari font for the characters Ahem lacks.
    let ahem = cascade(&[AHEM], 20.0);
    assert_eq!(ahem.glyph('A'), Some(a.clone()));
    assert_eq!(ahem.glyph('\u{928}'), Some(na.clone()));

    // Different characters have different glyphs in the same font.
    let b = ahem.glyph('B').expect("B has a glyph");
    assert_eq!(b.family, AHEM);
    assert_ne!(b.glyph, a.glyph);
}

#[test]
fn simple_text_is_measured_with_exact_ahem_widths() {
    let ahem = cascade(&[AHEM], 20.0);
    assert_eq!(ahem.shaper("ABC"), Shaper::Simple);
    assert!(close(ahem.width("ABC"), 60.0), "{}", ahem.width("ABC"));
    assert!(close(ahem.width("Hello world"), 220.0), "{}", ahem.width("Hello world"));
    assert!(close(ahem.width(""), 0.0));
    assert!(close(ahem.width_in_direction("ABC", true), 60.0));
    assert!(close(cascade(&[AHEM], 13.0).width("ABCD"), 52.0));

    // Both shapers give one glyph per Latin letter, each one em wide, at the letter's offset.
    for shaper in [Shaper::Simple, Shaper::Complex] {
        let run = ahem.shape("ABC", shaper, false);
        assert!(close(run.width, 60.0), "{shaper:?}: {run:?}");
        assert_eq!(run.glyphs.len(), 3, "{shaper:?}: {run:?}");
        for (i, glyph) in run.glyphs.iter().enumerate() {
            assert_eq!(glyph.family, AHEM, "{shaper:?}");
            assert!(close(glyph.advance, 20.0), "{shaper:?}: {run:?}");
            assert_eq!(glyph.offset, Some(i), "{shaper:?}: {run:?}");
        }
        assert_eq!(run.glyphs[0].glyph, ahem.glyph('A').unwrap().glyph, "{shaper:?}");
        assert_eq!(run.glyphs[2].glyph, ahem.glyph('C').unwrap().glyph, "{shaper:?}");
    }
}

#[test]
fn devanagari_is_shaped_with_harfbuzz() {
    let ahem = cascade(&[AHEM], 24.0);
    assert_eq!(ahem.shaper(NAMASTE), Shaper::Complex);
    let run = ahem.shape(NAMASTE, Shaper::Complex, false);
    // The conjunct and the vowel sign merge characters: fewer glyphs than the six code units, all from the
    // Devanagari font that fallback found, none of them the missing glyph.
    assert!(run.glyphs.len() >= 3 && run.glyphs.len() < 6, "{run:?}");
    for glyph in &run.glyphs {
        assert_eq!(glyph.family, DEVANAGARI, "{run:?}");
        assert_ne!(glyph.glyph, 0, "{run:?}");
    }
    // The first glyph is na, unchanged by shaping.
    assert_eq!(run.glyphs[0].glyph, ahem.glyph('\u{928}').unwrap().glyph);
    assert_eq!(run.glyphs[0].offset, Some(0));
    let advances: f32 = run.glyphs.iter().map(|g| g.advance).sum();
    assert!(run.width > 0.0);
    assert!(close(run.width, advances), "{run:?}");
    // Layout measures the run the same way.
    assert!(close(ahem.width(NAMASTE), run.width), "{} != {}", ahem.width(NAMASTE), run.width);
}

#[test]
fn a_run_mixing_scripts_uses_both_fonts() {
    let ahem = cascade(&[AHEM], 20.0);
    let text = format!("AB{NAMASTE}");
    let run = ahem.shape(&text, Shaper::Complex, false);
    assert_eq!(run.glyphs[0].family, AHEM);
    assert_eq!(run.glyphs[1].family, AHEM);
    assert!(run.glyphs[2..].iter().all(|g| g.family == DEVANAGARI), "{run:?}");
    let devanagari = ahem.shape(NAMASTE, Shaper::Complex, false);
    assert!(close(run.width, 40.0 + devanagari.width), "{} != 40 + {}", run.width, devanagari.width);
    assert!(close(ahem.width(&text), run.width));
}

#[test]
fn a_text_run_is_drawn_as_glyphs_into_a_graphics_context() {
    use paintlist::{GraphicsContext, Recorder, TextPainting};
    let ahem = cascade(&[AHEM], 20.0);
    // The engine's text painting (FontCascade::drawText, paintlist's) shapes the run and draws its glyphs; a recorder records them
    // with their font, one glyph run per font.
    let mut recorder = Recorder::new(100.0, 40.0);
    recorder.set_fill_color([0, 0, 255, 255]);
    let width = ahem.draw_text(&mut recorder, "ABC", false, gfxtypes::Point::new(5.0, 30.0));
    assert!(close(width, 60.0), "{width}");
    let list = recorder.take();
    assert_eq!(list.item_names(), ["set-inline-fill-color", "draw-glyphs"]);
    let item = list.item_text(1);
    assert!(item.contains("(length 3)"), "{item}");
    assert!(item.contains("(local-anchor (5,30))"), "{item}");

    // Text in two fonts is two glyph runs.
    let mut recorder = Recorder::new(200.0, 40.0);
    ahem.draw_text(&mut recorder, &format!("AB{NAMASTE}"), false, gfxtypes::Point::new(0.0, 30.0));
    assert_eq!(recorder.take().item_names(), ["draw-glyphs", "draw-glyphs"]);
}
