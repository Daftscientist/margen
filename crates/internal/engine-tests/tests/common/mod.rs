//! Shared by the test programs: the test fonts and images of the crates under test.
#![allow(dead_code)]

use std::path::PathBuf;
use std::sync::OnceLock;

/// A file under another crate's directory, such as `imgcodec/tests/data/rgba-2x2.png`.
pub fn crate_file(path: &str) -> PathBuf {
    sibling(path)
}

/// Installs the Skia font backend, as a host does, and points fontconfig at a configuration that lists only
/// textshape's test fonts (Ahem and Noto Sans Devanagari), so no system font takes part. Call it first in every test,
/// before any font is looked up: the font cache reads the configuration once, when it is created, and the variable
/// must be set before other threads read the environment.
pub fn private_fonts() {
    textshape::install();
    static CONFIG: OnceLock<PathBuf> = OnceLock::new();
    CONFIG.get_or_init(|| {
        let fonts = crate_file("textshape/tests/data");
        let dir = std::env::temp_dir().join(format!("engine-tests-fonts-{}", std::process::id()));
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

/// The width of `text` in Ahem at `size` pixels. Every Ahem glyph is one em wide, so it is `size` times the number
/// of characters.
pub fn ahem_width(text: &str, size: f32) -> f32 {
    let mut description = textshape::FontDescription::new();
    description.set_families(&[textshape::Family::Named("Ahem".into())]);
    description.set_size(size, size);
    textshape::FontCascade::new(&description).width(text)
}

/// The pixel at (`x`, `y`) of the first frame of one of imgcodec's sample images, as (red, green, blue, alpha), with
/// alpha left unpremultiplied.
pub fn sample_pixel(name: &str, x: u32, y: u32) -> (u8, u8, u8, u8) {
    let bytes = std::fs::read(crate_file(&format!("imgcodec/tests/data/{name}"))).expect("read the sample image");
    let options = imgcodec::Options { premultiply_alpha: false, ..imgcodec::Options::default() };
    let mut decoder = imgcodec::Decoder::with_options(&bytes, true, options).expect("a supported image");
    let [blue, green, red, alpha] = decoder.decode_frame(0).expect("the first frame decodes").pixel(x, y);
    (red, green, blue, alpha)
}

/// A path under another crate of the workspace, such as `margen-wtf/native`. Crates live in crates/, crates/support/
/// or crates/internal/.
fn sibling(path: &str) -> std::path::PathBuf {
    let mut root = std::path::PathBuf::from(env!("CARGO_MANIFEST_DIR"));
    while root.file_name().is_some_and(|n| n != "crates") {
        root.pop();
    }
    let name = path.split('/').next().unwrap();
    for group in ["", "support", "internal"] {
        if root.join(group).join(name).join("Cargo.toml").is_file() {
            return root.join(group).join(path);
        }
    }
    panic!("no crate {name} under {}", root.display());
}
