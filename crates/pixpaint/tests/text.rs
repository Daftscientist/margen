//! Text: the fonts (fontcore, on the Skia font backend that textshape installs) give the Ahem test font's glyphs,
//! and the Skia context draws them. Ahem's glyphs for letters are solid boxes one em wide, from 0.8 em above the
//! baseline to 0.2 em below it, so at 20 pixels and on a whole-pixel baseline every pixel is either inside a box or
//! outside all of them, and the checks are exact.

use gfxtypes::Point;
use paintlist::{GraphicsContext, Recorder, TextPainting};
use pixpaint::Surface;
use std::path::PathBuf;
use std::sync::OnceLock;
use textshape::{Family, FontCascade, FontDescription};

/// Point fontconfig at a configuration that lists only Ahem, before the first font lookup of the test process (the
/// font cache reads the configuration once, when it is created).
fn ahem(size: f32) -> FontCascade {
    // The Skia font backend, which finds fonts through fontconfig.
    textshape::install();
    static CONFIG: OnceLock<PathBuf> = OnceLock::new();
    CONFIG.get_or_init(|| {
        let fonts = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("tests/data");
        let dir = std::env::temp_dir().join(format!("pixpaint-fonts-{}", std::process::id()));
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

const BLUE: [u8; 4] = [0, 0, 255, 255];

/// Checks that exactly the pixels of the boxes `x0..x1` x `y0..y1` (each a glyph's box) have `color` and every other
/// pixel of the surface is transparent.
fn assert_boxes(surface: &Surface, boxes: &[(u32, u32, u32, u32)], color: [u8; 4]) {
    let (width, height) = surface.size();
    let pixels = surface.pixels();
    for y in 0..height {
        for x in 0..width {
            let inside = boxes.iter().any(|&(x0, y0, x1, y1)| (x0..x1).contains(&x) && (y0..y1).contains(&y));
            let at = (y as usize * width as usize + x as usize) * 4;
            let pixel: [u8; 4] = pixels[at..at + 4].try_into().unwrap();
            let expected = if inside { color } else { [0, 0, 0, 0] };
            assert_eq!(pixel, expected, "pixel ({x}, {y}) {}", if inside { "inside a glyph" } else { "outside the glyphs" });
        }
    }
}

#[test]
fn ahem_glyphs_replayed_from_a_display_list_are_solid_boxes() {
    let cascade = ahem(20.0);
    assert_eq!(cascade.primary_font().family, "Ahem");
    let font = cascade.primary_paint_font();
    let x = cascade.glyph('X').expect("Ahem has X").glyph;
    let space = cascade.glyph(' ').expect("Ahem has a space").glyph;

    // "X X" on the baseline y = 30 from x = 10: boxes at x 10..30 and 50..70, y 14..34; the space draws nothing.
    let mut recorder = Recorder::new(80.0, 40.0);
    recorder.set_fill_color(BLUE);
    recorder.draw_glyphs(&font, &[x, space, x], &[(20.0, 0.0), (20.0, 0.0), (20.0, 0.0)], Point::new(10.0, 30.0));
    let list = recorder.take();
    assert_eq!(list.item_names(), ["set-inline-fill-color", "draw-glyphs"]);
    // The list keeps the font: it is drawn after the cascade and the handle are gone.
    drop(font);
    drop(cascade);

    let mut surface = Surface::new(80, 40).unwrap();
    list.replay(&mut surface);
    assert_boxes(&surface, &[(10, 14, 30, 34), (50, 14, 70, 34)], BLUE);
}

#[test]
fn glyphs_drawn_directly_follow_the_transform() {
    let cascade = ahem(10.0);
    let font = cascade.primary_paint_font();
    let x = cascade.glyph('X').unwrap().glyph;
    // Two 10-pixel boxes on the baseline y = 8, moved by (5, 2): x 5..25, y 2..12.
    let mut surface = Surface::new(30, 20).unwrap();
    surface.save();
    surface.translate(5.0, 2.0);
    surface.set_fill_color([0, 128, 0, 255]);
    surface.draw_glyphs(&font, &[x, x], &[(10.0, 0.0), (10.0, 0.0)], Point::new(0.0, 8.0));
    surface.restore();
    assert_boxes(&surface, &[(5, 2, 25, 12)], [0, 128, 0, 255]);
}

#[test]
fn a_text_run_painted_by_the_font_layer_is_drawn_by_skia() {
    let cascade = ahem(20.0);
    // The engine's text painting (FontCascade::drawText, in paintlist) shapes "X X" and draws its glyphs into the
    // Skia context: boxes at x 10..30 and 50..70, from 16 pixels above the baseline y = 30 to 4 below it.
    let mut surface = Surface::new(80, 40).unwrap();
    surface.set_fill_color(BLUE);
    let width = cascade.draw_text(&mut surface, "X X", false, Point::new(10.0, 30.0));
    // Three advances of one em, up to the font backend's float rounding.
    assert!((width - 60.0).abs() <= 0.01, "{width}");
    assert_boxes(&surface, &[(10, 14, 30, 34), (50, 14, 70, 34)], BLUE);

    // Recorded first and replayed, the same text gives the same pixels.
    let mut recorder = Recorder::new(80.0, 40.0);
    recorder.set_fill_color(BLUE);
    cascade.draw_text(&mut recorder, "X X", false, Point::new(10.0, 30.0));
    let mut replayed = Surface::new(80, 40).unwrap();
    recorder.take().replay(&mut replayed);
    assert_eq!(replayed.pixels(), surface.pixels());
}
