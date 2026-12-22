use std::{env, fs, path::PathBuf};

/// System libraries the font backend's own C++ includes, by pkg-config name: FreeType (Skia's font scanner, through
/// Skia's headers) and HarfBuzz with its ICU glue (shaping complex text in SkiaHarfBuzzFont). margen-skia links
/// FreeType and HarfBuzz for Skia; `harfbuzz-icu` is this crate's own. fontconfig is not here: fonts come from
/// margen-fonts (the bundled set, or the host's fonts only when a caller asks), never from the machine's own catalogue.
const FONT_LIBRARIES: [&str; 3] = ["freetype2", "harfbuzz", "harfbuzz-icu"];

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");
    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());

    // The font layer is WebCore code that needs only what is below it: WTF and WebCore's config.h (margen-wtf), the
    // graphics value types (gfxtypes, which also holds PaintFont, the handle a Font is drawn by), the generic family names
    // (webnames), SharedBuffer for font bytes (resload, which brings webdata's roots), the drawing vocabulary its text
    // drawing code draws glyphs through (paintlist: GraphicsContext, the display list recorder, Path) and Skia's headers
    // (margen-skia, published outside the native-root scheme and forwarded by this crate to the ones above, which see
    // Skia's types through its font headers). No CSS, DOM, style, rendering or paint backend header is on the include
    // path, so a source that reaches one of them fails here.
    // The C functions are declared in include/margen/textshape.h, which the shim includes and the Rust declarations are
    // generated from.
    // font_set.h is the C interface of the ordered font list (src/font_set.h, next to MemoryFonts.cpp which implements it).
    let ffi = margen_build::Ffi::new("textshape")
        .header(manifest.join("src/font_set.h").to_str().unwrap())
        .dep("margen_paintlist", "paintlist::sys");
    let mut build = cc::Build::new();
    margen_build::Native::new()
        .root(&native)
        .dep("margen_paintlist")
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
    // margen-fonts' headers (the font source types MemoryFonts.cpp reads), and the include path dependents need to see
    // font_set.h.
    let fonts = env::var_os("DEP_MARGEN_FONTS_INCLUDE").unwrap();
    build.include(&fonts);
    let includes = env::join_paths([PathBuf::from(fonts), manifest.join("src")]).unwrap();
    println!("cargo:font_include={}", includes.to_string_lossy());
    for library in FONT_LIBRARIES {
        let found = pkg_config::Config::new().cargo_metadata(false).probe(library).unwrap_or_else(|e| {
            panic!("textshape needs the development files of {library} (found with pkg-config): {e}")
        });
        for path in found.include_paths {
            build.include(path);
        }
    }
    // The font cache's system lookups are replaced with lookups in the ordered in-memory font list. WebKit's style
    // selection, synthesis and sizing stay as they are, so the three files that held the lookups are not compiled as
    // they are: FontCache.cpp (whose private FontDataCaches the replacement manager needs), FontCacheSkia.cpp and
    // SkiaSystemFallbackFontCache.cpp are compiled as one unit, the last two with the region that talked to
    // fontconfig replaced (see `memory_port` and `fallback_cache`), followed by MemoryFonts.cpp.
    let mut port = None;
    let mut fallback = None;
    let mut font_cache = None;
    for source in margen_build::Native::sources(&manifest) {
        match source.file_name().unwrap().to_str().unwrap() {
            "FontCache.cpp" => font_cache = Some(source),
            "FontCacheSkia.cpp" => port = Some(memory_port(fs::read_to_string(source).unwrap())),
            "SkiaSystemFallbackFontCache.cpp" => {
                fallback = Some(fallback_cache(fs::read_to_string(source).unwrap()));
            }
            _ => {
                build.file(source);
            }
        }
    }
    let unit = out.join("MemoryFontCache.cpp");
    let cache = font_cache.expect("missing FontCache.cpp");
    let port = port.expect("missing FontCacheSkia.cpp");
    let fallback = fallback.expect("missing SkiaSystemFallbackFontCache.cpp");
    fs::write(&unit, format!("#include \"FontCache.cpp\"\n#include \"MemoryFonts.cpp\"\n{port}\n{fallback}")).unwrap();
    build.include(cache.parent().unwrap()).include(manifest.join("src")).file(unit);
    build.file(manifest.join("shim/textshape_ffi.cpp"));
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
    println!("cargo:rerun-if-changed=src/MemoryFonts.cpp");
    println!("cargo:rerun-if-changed=src/font_set.h");
}

/// Replaces the text from the first `start` up to (but not including) the next `end`. A change to WebKit that moves
/// either marker makes the build stop here, so the replacement is reviewed before the new code is compiled.
fn replace_region(code: &mut String, start: &str, end: &str, replacement: &str) {
    let first = code.find(start).unwrap_or_else(|| panic!("missing {start}"));
    let length = code[first..].find(end).unwrap_or_else(|| panic!("missing {end} after {start}"));
    code.replace_range(first..first + length, replacement);
}

/// FontCacheSkia.cpp with its fontconfig font manager and the two system-fallback paths (emoji and by character set)
/// replaced by one lookup in the active font list, so style selection, synthesis and sizing stay WebKit's own.
fn memory_port(mut code: String) -> String {
    assert!(code.contains("SkFontMgr_New_FontConfig"));
    replace_region(&mut code, "WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_BEGIN", "namespace WebCore {", "");
    replace_region(&mut code, "SkFontMgr& FontCache::fontManager() const", "static SkFontStyle skiaFontStyle", "");
    replace_region(
        &mut code,
        "bool isEmoji =",
        "if (!typeface)",
        "auto typeface = currentManager().active->forCluster(stringView);\n    ",
    );
    code
}

/// SkiaSystemFallbackFontCache.cpp without the fontconfig character-set scan: the class keeps its lifetime and its
/// `clear()`, and the fallback for a character cluster is a lookup in the active font list.
fn fallback_cache(mut code: String) -> String {
    replace_region(
        &mut code,
        "#include <fontconfig/fontconfig.h>",
        "SkiaSystemFallbackFontCache::SkiaSystemFallbackFontCache",
        "namespace WebCore {\n",
    );
    replace_region(
        &mut code,
        "    FcCharSet* charSet =",
        "void SkiaSystemFallbackFontCache::clear()",
        "    return currentManager().active->forCluster(stringView);\n}\n\n",
    );
    code
}
