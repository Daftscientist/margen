use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");
    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());

    // The value types are WebCore code. Everything they use below themselves is in margen-wtf: WTF (including the URL
    // parser), PAL's text codecs, WebCore's config.h, the per-thread data and the common atom strings.
    let mut build = cc::Build::new();
    margen_build::Native::new().root(&native).dep("margen_wtf").configure(&mut build);
    build.define("BUILDING_WebCore", None);
    build.define("STATICALLY_LINKED_WITH_PAL", None);
    build.define("STATICALLY_LINKED_WITH_WTF", None);
    for source in margen_build::Native::sources(&manifest) {
        build.file(source);
    }
    build.file(manifest.join("shim/webdata_ffi.cpp"));
    build.compile("margen_webdata");

    // Dependents (links = "margen_webdata") read DEP_MARGEN_WEBDATA_ROOT(S) for these headers, and
    // DEP_MARGEN_WEBDATA_LIB_DIR for the directory of the static library when their own C++ calls this crate's code.
    println!("cargo:root={}", native.display());
    println!("cargo:lib_dir={}", out.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
    println!("cargo:rerun-if-changed=native");
}
