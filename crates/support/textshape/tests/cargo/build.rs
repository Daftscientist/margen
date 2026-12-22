// SPDX-License-Identifier: LGPL-2.1-or-later
//! Cargo build for WebCore's Skia port with an in-memory font manager.
use std::{env, fs, path::PathBuf};

fn main() {
    let manifest = PathBuf::from(env::var_os("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");
    let out = PathBuf::from(env::var_os("OUT_DIR").unwrap());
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
    let fonts = env::var_os("DEP_MARGEN_FONTS_INCLUDE").unwrap();
    build.include(&fonts);
    let includes = env::join_paths([PathBuf::from(fonts), manifest.join("src")]).unwrap();
    println!("cargo:font_include={}", includes.to_string_lossy());
    build.define("BUILDING_WebCore", None);
    build.define("STATICALLY_LINKED_WITH_PAL", None);
    build.define("STATICALLY_LINKED_WITH_WTF", None);
    let libraries = ["freetype2", "harfbuzz", "harfbuzz-icu"];
    for library in libraries {
        let found = pkg_config::Config::new()
            .cargo_metadata(false)
            .probe(library)
            .unwrap();
        build.includes(found.include_paths);
    }
    // FontCache::fontManager needs the definition of FontDataCaches, which
    // lives in FontCache.cpp. Build the cache and its port as one unit.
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
    fs::write(
        &unit,
        format!("#include \"FontCache.cpp\"\n#include \"MemoryFonts.cpp\"\n{port}\n{fallback}"),
    )
    .unwrap();
    build
        .include(cache.parent().unwrap())
        .include(manifest.join("src"))
        .file(unit);
    build
        .file("shim/textshape_ffi.cpp")
        .file("shim/fonts_ffi.cpp");
    build.compile("margen_textshape");
    ffi.generate();
    for library in libraries {
        pkg_config::Config::new().probe(library).unwrap();
    }
    println!("cargo:root={}", native.display());
    println!("cargo:lib_dir={}", out.display());
    println!("cargo:rerun-if-changed=tests/cargo/build.rs");
    println!("cargo:rerun-if-changed=src/MemoryFonts.cpp");
    println!("cargo:rerun-if-changed=shim");
}

// Replace the text from one upstream marker up to (but excluding) the next.
// A change at either boundary needs review before we compile the new port.
fn replace_region(code: &mut String, start: &str, end: &str, replacement: &str) {
    let first = code
        .find(start)
        .unwrap_or_else(|| panic!("missing {start}"));
    let length = code[first..]
        .find(end)
        .unwrap_or_else(|| panic!("missing {end} after {start}"));
    code.replace_range(first..first + length, replacement);
}

// Keep WebCore's style selection, synthesis and sizing. Replace the platform
// manager and both platform-specific fallback paths with one cluster lookup.
fn memory_port(mut code: String) -> String {
    assert!(code.contains("SkFontMgr_New_FontConfig"));
    replace_region(
        &mut code,
        "WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_BEGIN",
        "namespace WebCore {",
        "",
    );
    replace_region(
        &mut code,
        "SkFontMgr& FontCache::fontManager() const",
        "static SkFontStyle skiaFontStyle",
        "",
    );
    replace_region(
        &mut code,
        "bool isEmoji =",
        "if (!typeface)",
        "auto typeface = currentManager().active->forCluster(stringView);\n    ",
    );
    code
}

// Some ports have a SkiaSystemFallbackFontCache member. Preserve its native
// lifetime and clear operation wherever declared, without the file scanner.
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
