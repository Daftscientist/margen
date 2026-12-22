use std::{env, path::PathBuf};

/// System libraries the font backend's own C++ includes, by pkg-config name: FreeType (Skia's font scanner, through
/// Skia's headers) and HarfBuzz with its ICU glue (shaping complex text in SkiaHarfBuzzFont). margen-skia links
/// FreeType and HarfBuzz for Skia; `harfbuzz-icu` is this crate's own. fontconfig is not here: fonts come from
/// margen-fonts (the bundled set, or the host's fonts only when a caller asks), never from the machine's own catalogue.
const FONT_LIBRARIES: [&str; 3] = ["freetype2", "harfbuzz", "harfbuzz-icu"];

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");
    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());

    // The font backend is WebCore code that implements the font classes' backend interface (fontcore's FontBackend.h)
    // with Skia's fonts and HarfBuzz, over the font set (margen-fonts), never the machine's fonts. It needs only what is
    // below it: the font classes (fontcore), WTF and WebCore's config.h (margen-wtf), the font values (fontvalues), the
    // graphics value types (gfxtypes), the generic family names (webnames), SharedBuffer for font bytes (resload, which
    // brings webdata's roots) and Skia's headers (margen-skia, published outside the native-root scheme). No drawing,
    // CSS, DOM, style, rendering or paint backend header is on the include path, so a source that reaches one of them
    // fails here.
    // The C functions are declared in include/margen/textshape.h, which the shim includes and the Rust declarations are
    // generated from.
    let ffi = margen_build::Ffi::new("textshape").dep("margen_fontcore", "fontcore::sys");
    let mut build = cc::Build::new();
    margen_build::Native::new()
        .root(&native)
        .dep("margen_fontcore")
        .dep("margen_fontvalues")
        .dep("margen_resload")
        .dep("margen_webnames")
        .dep("margen_gfxtypes")
        .dep("margen_wtf")
        .headers("margen_skia")
        .configure(&mut build);
    ffi.configure(&mut build);
    build.define("BUILDING_WebCore", None);
    build.define("STATICALLY_LINKED_WITH_PAL", None);
    build.define("STATICALLY_LINKED_WITH_WTF", None);
    // Fonts come from the font set (SkiaFontSet.h), not fontconfig. The whole-engine CMake build does not define this.
    build.define("MARGEN_FONT_SET", "1");
    // margen-fonts' header (the font source functions SkiaFontSet.cpp reads).
    build.include(env::var_os("DEP_MARGEN_FONTS_INCLUDE").expect("margen-fonts publishes its include directory"));
    for library in FONT_LIBRARIES {
        let found = pkg_config::Config::new().cargo_metadata(false).probe(library).unwrap_or_else(|e| {
            panic!("textshape needs the development files of {library} (found with pkg-config): {e}")
        });
        for path in found.include_paths {
            build.include(path);
        }
    }
    for source in margen_build::Native::sources(&manifest) {
        build.file(source);
    }
    build.file(manifest.join("shim/textshape_ffi.cpp"));
    build.compile("margen_textshape");
    ffi.generate();

    // This crate's C++ calls fontcore's, resload's (SharedBuffer), margen-fonts' and Skia's. src/lib.rs names those
    // crates, so their libraries, and the system libraries Skia links, are part of every link that includes this crate. The font libraries named above
    // are linked after the static library that calls them.
    for library in FONT_LIBRARIES {
        pkg_config::Config::new().probe(library).expect("probed above");
    }

    // Dependents (links = "margen_textshape") read DEP_MARGEN_TEXTSHAPE_ROOT(S) for these headers, and
    // DEP_MARGEN_TEXTSHAPE_LIB_DIR for the directory of the static library when their own C++ calls the Skia font
    // backend (pixpaint draws its fonts with Skia).
    println!("cargo:root={}", native.display());
    println!("cargo:lib_dir={}", out.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
}
