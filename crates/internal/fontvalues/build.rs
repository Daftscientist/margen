use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");
    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());

    // The font values are WebCore code that needs only WTF and WebCore's config.h (margen-wtf), the graphics value types
    // (gfxtypes) and the generic family names (webnames). No font backend, Skia, fontconfig, CSS or DOM header is on the
    // include path, so a source that reaches one of them fails here.
    // The C functions are declared in include/margen/fontvalues.h, which the shim includes and the Rust declarations are
    // generated from.
    let ffi = margen_build::Ffi::new("fontvalues");
    let mut build = cc::Build::new();
    margen_build::Native::new().root(&native).dep("margen_webnames").dep("margen_gfxtypes").dep("margen_wtf").configure(&mut build);
    ffi.configure(&mut build);
    build.define("BUILDING_WebCore", None);
    build.define("STATICALLY_LINKED_WITH_PAL", None);
    build.define("STATICALLY_LINKED_WITH_WTF", None);
    for source in margen_build::Native::sources(&manifest) {
        build.file(source);
    }
    build.file(manifest.join("shim/fontvalues_ffi.cpp"));
    build.compile("margen_fontvalues");
    ffi.generate();

    // Dependents (links = "margen_fontvalues") read DEP_MARGEN_FONTVALUES_ROOT(S) for these headers, and
    // DEP_MARGEN_FONTVALUES_LIB_DIR for the directory of the static library when their own C++ calls the font values.
    println!("cargo:root={}", native.display());
    println!("cargo:lib_dir={}", out.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
    println!("cargo:rerun-if-changed=native");
}
