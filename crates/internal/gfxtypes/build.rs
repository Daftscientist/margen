use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");
    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());

    // The value types are WebCore code that needs nothing below itself but WTF and WebCore's config.h, both in
    // margen-wtf. No Skia, font, image or DOM header is on the include path, so a dependency on any of them fails here.
    // The C functions are declared in include/margen/gfxtypes.h, which the shim includes and the Rust declarations are
    // generated from.
    let ffi = margen_build::Ffi::new("gfxtypes");
    let mut build = cc::Build::new();
    margen_build::Native::new().root(&native).dep("margen_wtf").configure(&mut build);
    ffi.configure(&mut build);
    build.define("BUILDING_WebCore", None);
    build.define("STATICALLY_LINKED_WITH_PAL", None);
    build.define("STATICALLY_LINKED_WITH_WTF", None);
    for source in margen_build::Native::sources(&manifest) {
        build.file(source);
    }
    build.file(manifest.join("shim/gfxtypes_ffi.cpp"));
    build.compile("margen_gfxtypes");
    ffi.generate();

    // Dependents (links = "margen_gfxtypes") read DEP_MARGEN_GFXTYPES_ROOT(S) for these headers, and
    // DEP_MARGEN_GFXTYPES_LIB_DIR for the directory of the static library when their own C++ calls these types.
    println!("cargo:root={}", native.display());
    println!("cargo:lib_dir={}", out.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
}
