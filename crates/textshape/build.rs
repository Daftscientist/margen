use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");
    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());

    // The font value layer is WebCore code that needs only what is below it: WTF and WebCore's config.h (margen-wtf),
    // the graphics value types (gfxtypes) and the generic family names (webnames). No Skia, HarfBuzz, CSS or DOM
    // header is on the include path, so a source that reaches one of them fails here.
    let mut build = cc::Build::new();
    margen_build::Native::new()
        .root(&native)
        .dep("margen_webnames")
        .dep("margen_gfxtypes")
        .dep("margen_wtf")
        .configure(&mut build);
    build.define("BUILDING_WebCore", None);
    build.define("STATICALLY_LINKED_WITH_PAL", None);
    build.define("STATICALLY_LINKED_WITH_WTF", None);
    for source in margen_build::Native::sources(&manifest) {
        build.file(source);
    }
    build.file(manifest.join("shim/textshape_ffi.cpp"));
    build.compile("margen_textshape");

    // Dependents (links = "margen_textshape") read DEP_MARGEN_TEXTSHAPE_ROOT(S) for these headers, and
    // DEP_MARGEN_TEXTSHAPE_LIB_DIR for the directory of the static library when their own C++ calls the font layer.
    println!("cargo:root={}", native.display());
    println!("cargo:lib_dir={}", out.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
    println!("cargo:rerun-if-changed=native");
}
