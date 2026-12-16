use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");

    let mut build = cc::Build::new();
    // This crate's sources, then the native roots of the crates below it: cssparse for WebCore's config.h, the export macros and the name tables
    // (headers only), and WTF.
    margen_build::Native::new().root(&native).dep("margen_cssparse").dep("margen_wtf").configure(&mut build);
    build.define("BUILDING_WebCore", None);
    for source in margen_build::Native::sources(&manifest) {
        build.file(source);
    }
    build.file(manifest.join("shim/htmlparse_ffi.cpp"));
    build.compile("margen_htmlparse");

    println!("cargo:root={}", native.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
    println!("cargo:rerun-if-changed=native");
}
