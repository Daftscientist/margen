use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");

    let mut build = cc::Build::new();
    // This crate's sources, then the native roots of the crates below it: htmlparse (SegmentedString, Attribute), the css model with the name
    // tables, resload (requests, responses, form data, cached resources), webdata (origins, URL schemes, MIME types, text decoding), and WTF.
    margen_build::Native::new().root(&native).dep("margen_htmlparse").dep("margen_cssparse").dep("margen_resload").dep("margen_webdata").dep("margen_wtf").configure(&mut build);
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
        ("STATICALLY_LINKED_WITH_PAL", None),
        ("STATICALLY_LINKED_WITH_WTF", None),
    ] {
        build.define(name, value);
    }
    // MARGEN_NATIVE_ONLY=<substring> compiles only the matching translation units (a quick compile check while working on the sources;
    // linking a test needs them all).
    let only = std::env::var("MARGEN_NATIVE_ONLY").ok();
    for source in margen_build::Native::sources(&manifest) {
        if only.as_deref().map_or(true, |o| source.to_string_lossy().contains(o)) {
            build.file(source);
        }
    }
    println!("cargo:rerun-if-env-changed=MARGEN_NATIVE_ONLY");
    build.file(manifest.join("shim/domtree_ffi.cpp"));
    build.compile("margen_domtree");

    // This crate's C++ calls resload's C++ (requests, responses, form data, cached resources) and webdata's C++ (origins, the security
    // policy, MIME types, text decoding). Rust links a dependency's native library only when the dependent's Rust code names that crate, so
    // the links are declared here; `-bundle` keeps one copy of each library. resload comes first: it calls webdata.
    let resload = std::env::var("DEP_MARGEN_RESLOAD_LIB_DIR").expect("resload publishes its library directory");
    println!("cargo:rustc-link-search=native={resload}");
    println!("cargo:rustc-link-lib=static:-bundle=margen_resload");
    let webdata = std::env::var("DEP_MARGEN_WEBDATA_LIB_DIR").expect("webdata publishes its library directory");
    println!("cargo:rustc-link-search=native={webdata}");
    println!("cargo:rustc-link-lib=static:-bundle=margen_webdata");

    println!("cargo:root={}", native.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
    println!("cargo:rerun-if-changed=native");
}
