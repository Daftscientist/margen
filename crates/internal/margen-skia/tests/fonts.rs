//! Skia's fonts: a family matched through fontconfig, loaded with FreeType and measured.
//!
//! The tests install exactly one font, Ahem (tests/data/Ahem.ttf), through a private fontconfig configuration, so they
//! do not depend on the fonts of the machine. Ahem's glyphs are simple boxes with known metrics: an em of 1000 units,
//! ascent 800 and descent 200, and most characters (such as `X`) are a full em-wide box from the ascent to the descent.

use std::path::PathBuf;
use std::sync::OnceLock;

use margen_skia::probe::measure_glyph;

/// Point fontconfig at a configuration that lists only this crate's test fonts, once for the test process (fontconfig
/// reads FONTCONFIG_FILE each time Skia loads its configuration, which `measure_glyph` does on every call).
fn private_fonts() {
    static CONFIG: OnceLock<PathBuf> = OnceLock::new();
    CONFIG.get_or_init(|| {
        let fonts = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("tests/data");
        let dir = std::env::temp_dir().join(format!("margen-skia-fonts-{}", std::process::id()));
        std::fs::create_dir_all(&dir).expect("create the fontconfig directory");
        let config = dir.join("fonts.conf");
        let text = format!(
            "<?xml version=\"1.0\"?>\n<!DOCTYPE fontconfig SYSTEM \"fonts.dtd\">\n<fontconfig>\n  <dir>{}</dir>\n  <cachedir>{}</cachedir>\n</fontconfig>\n",
            fonts.display(),
            dir.join("cache").display()
        );
        std::fs::write(&config, text).expect("write fonts.conf");
        std::env::set_var("FONTCONFIG_FILE", &config);
        #[cfg(windows)]
        set_for_c_libraries("FONTCONFIG_FILE", config.to_str().expect("a UTF-8 temporary directory"));
        config
    });
}

/// On Windows, C libraries such as fontconfig read environment variables from a copy that the C runtime makes when the
/// process starts. `std::env::set_var` changes the process's own variables and not that copy.
#[cfg(windows)]
fn set_for_c_libraries(name: &str, value: &str) {
    use std::ffi::{c_char, c_int, CString};
    extern "C" {
        fn _putenv_s(name: *const c_char, value: *const c_char) -> c_int;
    }
    let (name, value) = (CString::new(name).unwrap(), CString::new(value).unwrap());
    // SAFETY: both strings are NUL-terminated, and the C runtime copies them. The tests of this file wait for this call
    // before they call C code that reads the environment.
    assert_eq!(unsafe { _putenv_s(name.as_ptr(), value.as_ptr()) }, 0, "set {name:?} for the C runtime");
}

fn close(actual: f32, expected: f32) -> bool {
    (actual - expected).abs() <= 0.5
}

#[test]
fn ahem_is_matched_by_family_and_its_box_glyph_measured() {
    private_fonts();
    let size = 50.0;
    let x = measure_glyph("Ahem", size, 'X').expect("fontconfig matches Ahem from the private configuration");
    assert_eq!(x.family, "Ahem");
    assert_ne!(x.glyph, 0);
    // One em wide, from the ascent (0.8 em above the baseline) to the descent (0.2 em below).
    assert!(close(x.advance, size), "advance {}", x.advance);
    let b = x.bounds;
    assert!(close(b.left, 0.0) && close(b.right, size), "horizontal bounds {b:?}");
    assert!(close(b.top, -0.8 * size) && close(b.bottom, 0.2 * size), "vertical bounds {b:?}");
    assert!(close(x.ascent, -0.8 * size) && close(x.descent, 0.2 * size), "ascent {} descent {}", x.ascent, x.descent);
}

#[test]
fn measurements_scale_with_the_font_size() {
    private_fonts();
    for size in [10.0, 20.0, 64.0] {
        let x = measure_glyph("Ahem", size, 'X').expect("Ahem");
        assert!(close(x.advance, size), "advance {} at size {size}", x.advance);
    }
}

#[test]
fn a_space_advances_without_ink() {
    private_fonts();
    let space = measure_glyph("Ahem", 40.0, ' ').expect("Ahem has a space");
    assert!(close(space.advance, 40.0), "advance {}", space.advance);
    assert!(space.bounds.right <= space.bounds.left && space.bounds.bottom <= space.bounds.top, "a space has no ink: {:?}", space.bounds);
}

#[test]
fn family_names_match_without_regard_to_case() {
    private_fonts();
    assert_eq!(measure_glyph("ahem", 20.0, 'X').expect("fontconfig compares family names case-insensitively").family, "Ahem");
}

#[test]
fn a_family_that_is_not_installed_matches_nothing() {
    private_fonts();
    // Fontconfig would hand back its best font (Ahem, the only one); Skia's manager refuses a font of another family,
    // as the engine's font cache relies on.
    assert_eq!(measure_glyph("No Such Family", 20.0, 'X'), None);
}
