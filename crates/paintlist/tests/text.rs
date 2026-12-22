//! Text: the fonts (fontcore, on the Skia font backend that textshape installs) shape a string with the Ahem test
//! font, and drawing the glyphs records them, with the font, in a display list item. Ahem's glyphs are one em wide,
//! so the advances are exact.

use gfxtypes::{Point, Rect};
use paintlist::{GraphicsContext, Recorder, TextOptions, TextPainting};
use std::path::PathBuf;
use std::sync::OnceLock;
use textshape::{Family, FontCascade, FontDescription, Shaper};

/// Point fontconfig at a configuration that lists only Ahem, before the first font lookup of the test process (the
/// font cache reads the configuration once, when it is created).
fn ahem(size: f32) -> FontCascade {
    // The Skia font backend, which finds fonts through fontconfig.
    textshape::install();
    static CONFIG: OnceLock<PathBuf> = OnceLock::new();
    CONFIG.get_or_init(|| {
        let fonts = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("tests/data");
        let dir = std::env::temp_dir().join(format!("paintlist-fonts-{}", std::process::id()));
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
    let mut description = FontDescription::new();
    description.set_families(&[Family::Named("Ahem".into())]);
    description.set_size(size, size);
    FontCascade::new(&description)
}

#[test]
fn shaped_glyphs_are_recorded_with_their_font() {
    let cascade = ahem(20.0);
    assert_eq!(cascade.primary_font().family, "Ahem");
    let run = cascade.shape("ABC", Shaper::Simple, false);
    let glyphs: Vec<u16> = run.glyphs.iter().map(|g| g.glyph).collect();
    let advances: Vec<(f32, f32)> = run.glyphs.iter().map(|g| (g.advance, 0.0)).collect();
    // One em each, up to the font backend's float rounding.
    assert_eq!(advances.len(), 3);
    assert!(advances.iter().all(|&(x, y)| (x - 20.0).abs() <= 0.01 && y == 0.0), "{advances:?}");

    let font = cascade.primary_paint_font();
    let mut recorder = Recorder::new(100.0, 40.0);
    // Glyphs are filled with the fill colour; black is the default, so blue makes a state change.
    recorder.set_fill_color([0, 0, 255, 255]);
    recorder.draw_glyphs(&font, &glyphs, &advances, Point::new(5.0, 30.0));
    let list = recorder.take();
    assert_eq!(list.item_names(), ["set-inline-fill-color", "draw-glyphs"]);
    let item = list.item_text(1);
    assert!(item.contains("(local-anchor (5,30))"), "{item}");
    assert!(item.contains("(length 3)"), "{item}");

    // The list keeps the font: it can be replayed after the cascade and the handle are gone.
    paintlist::install_null_backend();
    drop(font);
    drop(cascade);
    let mut copy = Recorder::new(100.0, 40.0);
    list.replay(&mut copy);
    let replayed = copy.take();
    assert_eq!(replayed.item_names(), list.item_names());
    assert_eq!(replayed.to_text(TextOptions::default()), list.to_text(TextOptions::default()));
}

#[test]
fn text_is_drawn_among_other_items_in_order() {
    let cascade = ahem(10.0);
    let font = cascade.primary_paint_font();
    let glyph = cascade.glyph('X').expect("Ahem has X").glyph;
    let mut recorder = Recorder::new(100.0, 100.0);
    recorder.fill_rect_with_color(Rect::new(0.0, 0.0, 100.0, 100.0), [255, 255, 255, 255]);
    recorder.save();
    recorder.translate(10.0, 10.0);
    recorder.draw_glyphs(&font, &[glyph, glyph], &[(10.0, 0.0), (10.0, 0.0)], Point::new(0.0, 8.0));
    recorder.restore();
    let list = recorder.take();
    assert_eq!(list.item_names(), ["fill-rect-with-color", "save", "translate", "draw-glyphs", "restore"]);
    assert!(list.item_text(3).contains("(length 2)"), "{}", list.item_text(3));
}
