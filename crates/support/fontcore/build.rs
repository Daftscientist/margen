use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");
    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());

    // The font classes are WebCore code that needs only what is below them: WTF and WebCore's config.h (margen-wtf), the
    // font values (fontvalues), the graphics value types (gfxtypes), the generic family names (webnames) and SharedBuffer
    // (resload, which brings webdata's roots). What reads font files is the font backend, behind FontBackend.h, which
    // the host installs: no Skia, HarfBuzz, fontconfig or FreeType header is on the include path, and no CSS, DOM,
    // style, rendering or painting header either, so a source that reaches one of them fails here.
    // The C functions are declared in include/margen/fontcore.h, which the shim includes and the Rust declarations are
    // generated from.
    let ffi = margen_build::Ffi::new("fontcore").dep("margen_fontvalues", "fontvalues::sys");
    let mut build = cc::Build::new();
    margen_build::Native::new()
        .root(&native)
        .dep("margen_fontvalues")
        .dep("margen_resload")
        .dep("margen_webnames")
        .dep("margen_gfxtypes")
        .dep("margen_wtf")
        .configure(&mut build);
    ffi.configure(&mut build);
    build.define("BUILDING_WebCore", None);
    build.define("STATICALLY_LINKED_WITH_PAL", None);
    build.define("STATICALLY_LINKED_WITH_WTF", None);
    // zlib, for WOFF web fonts (WOFFFileFormat.cpp decompresses their tables). It is a portable library, not an
    // operating system service.
    let zlib = pkg_config::Config::new().cargo_metadata(false).probe("zlib").unwrap_or_else(|e| panic!("fontcore needs the development files of zlib (found with pkg-config): {e}"));
    for path in zlib.include_paths {
        build.include(path);
    }
    for source in margen_build::Native::sources(&manifest) {
        build.file(source);
    }
    build.file(manifest.join("shim/fontcore_ffi.cpp"));
    build.compile("margen_fontcore");
    ffi.generate();
    // Linked after the static library that calls it.
    pkg_config::Config::new().probe("zlib").expect("probed above");

    // Dependents (links = "margen_fontcore") read DEP_MARGEN_FONTCORE_ROOT(S) for these headers, and
    // DEP_MARGEN_FONTCORE_LIB_DIR for the directory of the static library when their own C++ calls the font classes.
    println!("cargo:root={}", native.display());
    println!("cargo:lib_dir={}", out.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
    println!("cargo:rerun-if-changed=native");
}
