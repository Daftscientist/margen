use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");

    // The C functions are declared in include/margen/htmlparse.h, which the shim includes and the Rust declarations are
    // generated from.
    let ffi = margen_build::Ffi::new("htmlparse");
    let mut build = cc::Build::new();
    // This crate's sources, then the native roots of the crates below it: webnames for QualifiedName and the HTML name
    // table (headers only), and margen-wtf for WTF, WebCore's config.h and the export macros.
    margen_build::Native::new().root(&native).dep("margen_webnames").dep("margen_wtf").configure(&mut build);
    ffi.configure(&mut build);
    build.define("BUILDING_WebCore", None);
    for source in margen_build::Native::sources(&manifest) {
        build.file(source);
    }
    build.file(manifest.join("shim/htmlparse_ffi.cpp"));
    build.compile("margen_htmlparse");
    ffi.generate();

    println!("cargo:root={}", native.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
}
