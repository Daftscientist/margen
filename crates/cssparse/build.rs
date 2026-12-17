use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");

    let mut build = cc::Build::new();
    margen_build::Native::new().root(&native).dep("margen_textshape").dep("margen_webnames").dep("margen_resload").dep("margen_webdata").dep("margen_gfxtypes").dep("margen_wtf").configure(&mut build);
    build.define("BUILDING_WebCore", None);
    // The engine compiles with Skia types in its graphics headers (`USE(SKIA)`); the crate vendors those headers only and links no Skia.
    for (name, value) in [
        ("SK_ASSUME_GL", Some("0")),
        ("SK_ASSUME_GL_ES", Some("1")),
        ("SK_ASSUME_WEBGL", Some("0")),
        ("SK_DISABLE_LEGACY_GL_MAKE_NATIVE_INTERFACE", None),
        ("SK_DISABLE_LEGACY_IMAGE_READBUFFER", None),
        ("SK_DISABLE_LEGACY_INIT_DECODERS", None),
        ("SK_DISABLE_LEGACY_PNG_WRITEBUFFER", None),
        ("SK_DISABLE_TRACING", None),
        ("SK_DISABLE_WEBGL_INTERFACE", None),
        ("SK_ENABLE_PRECOMPILE", None),
        ("SK_R32_SHIFT", Some("16")),
        ("SK_RELEASE", None),
        // As margen-skia compiles Skia: sk_sp is passed in registers, so calls between this code and Skia agree.
        ("SK_TRIVIAL_ABI", Some("[[clang::trivial_abi]]")),
        ("STATICALLY_LINKED_WITH_PAL", None),
        ("STATICALLY_LINKED_WITH_WTF", None),
    ] {
        build.define(name, value);
    }
    for source in margen_build::Native::sources(&manifest) {
        build.file(source);
    }
    build.file(manifest.join("shim/cssparse_ffi.cpp"));
    build.compile("margen_cssparse");

    // This crate's C++ calls webnames' C++ (qualified names, the element and attribute tables). Rust links a
    // dependency's native library only when the dependent's Rust code names that crate, and nothing in src/ needs
    // webnames' Rust API, so the link is declared here, next to the native code that needs it. `-bundle` keeps a
    // single copy of the library: the final link takes it from webnames' build directory instead of this crate
    // carrying a second one.
    let webnames = std::env::var("DEP_MARGEN_WEBNAMES_LIB_DIR").expect("webnames publishes its library directory");
    println!("cargo:rustc-link-search=native={webnames}");
    println!("cargo:rustc-link-lib=static:-bundle=margen_webnames");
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
    println!("cargo:rerun-if-changed=native");
}
