use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");
    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());

    let mut build = cc::Build::new();
    // This crate's sources, then the native roots of the crates below it: svgdom (with markdom's, the SVG element classes and
    // the style data headers they share), the DOM, the CSS model, fonts, resources and, under them, the value crates and WTF.
    // No render tree, layout, page or animation runtime header is on the include path.
    margen_build::Native::new()
        .root(&native)
        .dep("margen_svgdom")
        .dep("margen_domtree")
        .dep("margen_cssparse")
        .dep("margen_textshape")
        .dep("margen_resload")
        .dep("margen_wtf")
        .configure(&mut build);
    // The font backend's headers (textshape) name Skia's typeface and font types.
    margen_build::use_published_headers(&mut build, "margen_skia");
    build.define("BUILDING_WebCore", None);
    // The engine compiles with Skia types in its graphics headers (`USE(SKIA)`); the crate includes those headers only.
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
    // MARGEN_NATIVE_ONLY=<substring> compiles only the matching translation units (a quick compile check while working on the sources;
    // linking a test needs them all).
    let only = std::env::var("MARGEN_NATIVE_ONLY").ok();
    for source in margen_build::Native::sources(&manifest) {
        if only.as_deref().map_or(true, |o| source.to_string_lossy().contains(o)) {
            build.file(source);
        }
    }
    println!("cargo:rerun-if-env-changed=MARGEN_NATIVE_ONLY");
    build.file(manifest.join("shim/cssstyle_ffi.cpp"));
    build.compile("margen_cssstyle");

    // Dependents (links = "margen_cssstyle") read DEP_MARGEN_CSSSTYLE_ROOT(S) for these headers, and DEP_MARGEN_CSSSTYLE_LIB_DIR
    // for the directory of the static library when their own C++ calls this crate's code.
    println!("cargo:root={}", native.display());
    println!("cargo:lib_dir={}", out.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
    println!("cargo:rerun-if-changed=native");
}
