use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");
    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());

    // The value types are WebCore code. Everything they use below themselves is in margen-wtf: WTF (including the URL
    // parser), PAL's text codecs, WebCore's config.h, the per-thread data and the common atom strings.
    // The C functions are declared in include/margen/webdata.h, which the shim includes and the Rust declarations are
    // generated from.
    let ffi = margen_build::Ffi::new("webdata");
    let mut build = cc::Build::new();
    margen_build::Native::new().root(&native).dep("margen_wtf").configure(&mut build);
    ffi.configure(&mut build);
    build.define("BUILDING_WebCore", None);
    build.define("STATICALLY_LINKED_WITH_PAL", None);
    build.define("STATICALLY_LINKED_WITH_WTF", None);
    for source in margen_build::Native::sources(&manifest) {
        build.file(source);
    }
    build.file(manifest.join("shim/webdata_ffi.cpp"));
    build.compile("margen_webdata");

    // Test support, linked only by this crate's tests (cargo_metadata(false) keeps it off the crate's own link line; the tests name it with
    // #[link]): C functions over the HTML number and date value types.
    let mut fixture = cc::Build::new();
    margen_build::Native::new().root(&native).dep("margen_wtf").configure(&mut fixture);
    fixture.define("BUILDING_WebCore", None).define("STATICALLY_LINKED_WITH_PAL", None).define("STATICALLY_LINKED_WITH_WTF", None);
    fixture.file(manifest.join("tests/fixture/values_fixture.cpp")).cargo_metadata(false);
    fixture.compile("margen_webdata_test_fixture");
    ffi.generate();

    // Dependents (links = "margen_webdata") read DEP_MARGEN_WEBDATA_ROOT(S) for these headers, and
    // DEP_MARGEN_WEBDATA_LIB_DIR for the directory of the static library when their own C++ calls this crate's code.
    println!("cargo:root={}", native.display());
    println!("cargo:lib_dir={}", out.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
    println!("cargo:rerun-if-changed=tests/fixture");
}
