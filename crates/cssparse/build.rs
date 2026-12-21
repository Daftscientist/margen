use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");

    // The C functions are declared in include/margen/cssparse.h, which the shim includes and the Rust declarations are
    // generated from.
    let ffi = margen_build::Ffi::new("cssparse");
    let mut build = cc::Build::new();
    margen_build::Native::new().root(&native).dep("margen_textshape").dep("margen_paintlist").dep("margen_webnames").dep("margen_resload").dep("margen_webdata").dep("margen_gfxtypes").dep("margen_wtf").configure(&mut build);
    ffi.configure(&mut build);
    build.define("BUILDING_WebCore", None);
    // The engine compiles with Skia types in its graphics headers (`USE(SKIA)`). Skia's headers and the definitions
    // they need come from margen-skia, through textshape (see `Native::headers`); this crate links no Skia itself.
    build.define("STATICALLY_LINKED_WITH_PAL", None);
    build.define("STATICALLY_LINKED_WITH_WTF", None);
    for source in margen_build::Native::sources(&manifest) {
        build.file(source);
    }
    build.file(manifest.join("shim/cssparse_ffi.cpp"));
    build.compile("margen_cssparse");
    ffi.generate();

    // This crate's C++ calls webnames' C++ (qualified names, the element and attribute tables). Rust links a
    // dependency's native library only when the dependent's Rust code names that crate, and nothing in src/ needs
    // webnames' Rust API, so the link is declared here, next to the native code that needs it. `-bundle` keeps a
    // single copy of the library: the final link takes it from webnames' build directory instead of this crate
    // carrying a second one.
    let webnames = std::env::var("DEP_MARGEN_WEBNAMES_LIB_DIR").expect("webnames publishes its library directory");
    println!("cargo:rustc-link-search=native={webnames}");
    println!("cargo:rustc-link-lib=static:-bundle=margen_webnames");
    // The same for paintlist (the drawing vocabulary: paths, gradients, images as handles, the graphics context that
    // the theme and style image values draw through). It is linked before the crates it calls.
    let paintlist = std::env::var("DEP_MARGEN_PAINTLIST_LIB_DIR").expect("paintlist publishes its library directory");
    println!("cargo:rustc-link-search=native={paintlist}");
    println!("cargo:rustc-link-lib=static:-bundle=margen_paintlist");
    // The same for resload (resource requests and loader options, the cached resources style sheets load through). It
    // is linked before webdata and gfxtypes, which it calls.
    let resload = std::env::var("DEP_MARGEN_RESLOAD_LIB_DIR").expect("resload publishes its library directory");
    println!("cargo:rustc-link-search=native={resload}");
    println!("cargo:rustc-link-lib=static:-bundle=margen_resload");
    // The same for webdata (URLs, origins, MIME and content types, HTTP header names).
    let webdata = std::env::var("DEP_MARGEN_WEBDATA_LIB_DIR").expect("webdata publishes its library directory");
    println!("cargo:rustc-link-search=native={webdata}");
    println!("cargo:rustc-link-lib=static:-bundle=margen_webdata");
    // The same for gfxtypes: the CSS values and their consumers above compute with its colours, geometry and
    // transforms in C++.
    let gfxtypes = std::env::var("DEP_MARGEN_GFXTYPES_LIB_DIR").expect("gfxtypes publishes its library directory");
    println!("cargo:rustc-link-search=native={gfxtypes}");
    println!("cargo:rustc-link-lib=static:-bundle=margen_gfxtypes");
    // textshape is not declared here: the CSS font properties and the font face rules compute with its font
    // descriptions, feature settings and text flags in C++, and src/lib.rs names the crate, which links its library
    // together with Skia and the system font libraries the font backend needs.

    println!("cargo:root={}", native.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
}
