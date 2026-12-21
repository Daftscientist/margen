use std::path::PathBuf;

/// System libraries the font backend's own C++ includes, by pkg-config name: fontconfig (the font cache asks it for
/// families and fallback fonts), FreeType (Skia's font scanner, through Skia's headers) and HarfBuzz with its ICU
/// glue (shaping complex text in SkiaHarfBuzzFont). margen-skia links fontconfig, FreeType and HarfBuzz for Skia;
/// `harfbuzz-icu` is this crate's own.
const FONT_LIBRARIES: [&str; 4] = ["fontconfig", "freetype2", "harfbuzz", "harfbuzz-icu"];

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");
    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());

    // The font backend is WebCore code that needs only what is below it: WTF and WebCore's config.h (margen-wtf), the font
    // values it resolves (fontvalues), the graphics value types (gfxtypes, which also holds PaintFont, the handle a Font is drawn by), the generic family names
    // (webnames), SharedBuffer for font bytes (resload, which brings webdata's roots), the drawing vocabulary its text
    // drawing code draws glyphs through (paintlist: GraphicsContext, the display list recorder, Path) and Skia's headers
    // (margen-skia, published outside the native-root scheme and forwarded by this crate to the ones above, which see
    // Skia's types through its font headers). No CSS, DOM, style, rendering or paint backend header is on the include
    // path, so a source that reaches one of them fails here.
    // The C functions are declared in include/margen/textshape.h, which the shim includes and the Rust declarations are
    // generated from.
    let ffi = margen_build::Ffi::new("textshape").dep("margen_fontvalues", "fontvalues::sys").dep("margen_paintlist", "paintlist::sys");
    let mut build = cc::Build::new();
    margen_build::Native::new()
        .root(&native)
        .dep("margen_paintlist")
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
    build.file(manifest.join("shim/fonts_ffi.cpp"));
    build.compile("margen_textshape");
    ffi.generate();

    // This crate's C++ calls resload's (SharedBuffer) and Skia's. src/lib.rs names both crates, so their libraries, and
    // the system libraries Skia links, are part of every link that includes this crate. The font libraries named above
    // are linked after the static library that calls them.
    for library in FONT_LIBRARIES {
        pkg_config::Config::new().probe(library).expect("probed above");
    }

    // Dependents (links = "margen_textshape") read DEP_MARGEN_TEXTSHAPE_ROOT(S) for these headers, and
    // DEP_MARGEN_TEXTSHAPE_LIB_DIR for the directory of the static library when their own C++ calls the font layer.
    println!("cargo:root={}", native.display());
    println!("cargo:lib_dir={}", out.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
}
