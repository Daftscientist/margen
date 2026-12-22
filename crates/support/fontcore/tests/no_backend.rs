//! Fonts with no font backend installed: the font classes still work, but there are no fonts. Every font is an empty
//! face (FontCache's last resort when the backend has nothing), with zero metrics and no glyphs, so text measures zero
//! pixels and no family is found. Layout and style can run this way; they get real fonts once a host installs a backend
//! (textshape's tests run the same calls over real fonts).

use fontcore::{installed_family, Family, FontCascade, FontDescription, Shaper};

fn cascade(families: &[&str], size: f32) -> FontCascade {
    let mut description = FontDescription::new();
    description.set_families(&families.iter().map(|f| Family::Named(f.to_string())).collect::<Vec<_>>());
    description.set_size(size, size);
    FontCascade::new(&description)
}

#[test]
fn no_family_is_found() {
    assert_eq!(installed_family("Ahem"), None);
    assert_eq!(installed_family("serif"), None);
}

#[test]
fn the_primary_font_is_an_empty_face_at_the_requested_size() {
    let font = cascade(&["Ahem", "serif"], 20.0).primary_font();
    assert_eq!(font.family, "");
    assert_eq!(font.size, 20.0);
    assert_eq!((font.ascent, font.descent, font.line_spacing, font.x_height), (0.0, 0.0, 0.0, 0.0));
}

#[test]
fn no_character_has_a_glyph() {
    let fonts = cascade(&["Ahem"], 20.0);
    assert_eq!(fonts.glyph('A'), None);
    assert_eq!(fonts.glyph('\u{928}'), None);
}

#[test]
fn text_measures_zero_with_either_shaper() {
    let fonts = cascade(&["Ahem"], 20.0);
    assert_eq!(fonts.width("ABC"), 0.0);
    assert_eq!(fonts.width_in_direction("ABC", true), 0.0);
    // The shaper the engine picks does not depend on the fonts: Devanagari needs the complex path.
    assert_eq!(fonts.shaper("ABC"), Shaper::Simple);
    assert_eq!(fonts.shaper("\u{928}\u{92E}"), Shaper::Complex);
    for shaper in [Shaper::Simple, Shaper::Complex] {
        let run = fonts.shape("ABC", shaper, false);
        assert_eq!(run.width, 0.0, "{shaper:?}");
        assert!(run.glyphs.iter().all(|g| g.advance == 0.0), "{shaper:?}: {:?}", run.glyphs);
    }
}
