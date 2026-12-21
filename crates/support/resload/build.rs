use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");
    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());

    // Resource loading values sit on the web value types (webdata) and the graphics value types (gfxtypes), over
    // WTF. No page, frame, DOM, style or loader header is on the include path, so a dependency on any of them fails here.
    // The C functions are declared in include/margen/resload.h, which the shim includes and the Rust declarations are
    // generated from.
    let ffi = margen_build::Ffi::new("resload");
    let mut build = cc::Build::new();
    margen_build::Native::new().root(&native).dep("margen_webdata").dep("margen_gfxtypes").dep("margen_wtf").configure(&mut build);
    ffi.configure(&mut build);
    build.define("BUILDING_WebCore", None);
    build.define("STATICALLY_LINKED_WITH_PAL", None);
    build.define("STATICALLY_LINKED_WITH_WTF", None);
    for source in margen_build::Native::sources(&manifest) {
        build.file(source);
    }
    build.file(manifest.join("shim/resload_ffi.cpp"));
    build.compile("margen_resload");
    ffi.generate();

    // This crate's C++ calls webdata's and gfxtypes' C++. Rust links a dependency's native library only when the
    // dependent's Rust code names that crate, and nothing in src/ needs their Rust APIs, so the links are declared
    // here, next to the native code that needs them. `-bundle` keeps a single copy of each library.
    for dep in ["WEBDATA", "GFXTYPES"] {
        let dir = std::env::var(format!("DEP_MARGEN_{dep}_LIB_DIR")).expect("the crate publishes its library directory");
        println!("cargo:rustc-link-search=native={dir}");
        println!("cargo:rustc-link-lib=static:-bundle=margen_{}", dep.to_lowercase());
    }

    // Dependents (links = "margen_resload") read DEP_MARGEN_RESLOAD_ROOT(S) for these headers, and
    // DEP_MARGEN_RESLOAD_LIB_DIR for the directory of the static library when their own C++ calls this crate's code.
    println!("cargo:root={}", native.display());
    println!("cargo:lib_dir={}", out.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
}
