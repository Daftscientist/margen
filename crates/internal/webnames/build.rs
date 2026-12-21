use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");
    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());

    // The tables are WebCore code. Everything they use below themselves is in margen-wtf: WTF, WebCore's config.h,
    // the per-thread data (ThreadGlobalData, which holds the qualified name cache and the event names) and the
    // common atom strings.
    // The C functions are declared in include/margen/webnames.h, which the shim includes and the Rust declarations are
    // generated from.
    let ffi = margen_build::Ffi::new("webnames");
    let mut build = cc::Build::new();
    margen_build::Native::new().root(&native).dep("margen_wtf").configure(&mut build);
    ffi.configure(&mut build);
    build.define("BUILDING_WebCore", None);
    build.define("STATICALLY_LINKED_WITH_PAL", None);
    build.define("STATICALLY_LINKED_WITH_WTF", None);
    for source in margen_build::Native::sources(&manifest) {
        build.file(source);
    }
    build.file(manifest.join("shim/webnames_ffi.cpp"));
    build.compile("margen_webnames");
    ffi.generate();

    // Dependents (links = "margen_webnames") read DEP_MARGEN_WEBNAMES_ROOT(S) for these headers, and
    // DEP_MARGEN_WEBNAMES_LIB_DIR for the directory of the static library when their own C++ calls the tables.
    println!("cargo:root={}", native.display());
    println!("cargo:lib_dir={}", out.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
}
