use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");
    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());

    // The C functions are declared in include/margen/cssstyle.h, which the shim includes and the Rust declarations are
    // generated from.
    let ffi = margen_build::Ffi::new("cssstyle").dep("margen_domtree", "domtree::sys");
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
    ffi.configure(&mut build);
    build.define("BUILDING_WebCore", None);
    // The engine compiles with Skia types in its graphics headers (`USE(SKIA)`). Skia's headers and the definitions
    // they need come from margen-skia, through textshape (see `Native::headers`); this crate links no Skia itself.
    build.define("STATICALLY_LINKED_WITH_PAL", None);
    build.define("STATICALLY_LINKED_WITH_WTF", None);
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
    ffi.generate();

    // Dependents (links = "margen_cssstyle") read DEP_MARGEN_CSSSTYLE_ROOT(S) for these headers, and DEP_MARGEN_CSSSTYLE_LIB_DIR
    // for the directory of the static library when their own C++ calls this crate's code.
    println!("cargo:root={}", native.display());
    println!("cargo:lib_dir={}", out.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
}
