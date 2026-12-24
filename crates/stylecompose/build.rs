use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");
    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());

    // The C functions are declared in include/margen/stylecompose.h, which the shims include and the Rust declarations are
    // generated from. The shims also call the C functions of rendertree, declared in margen/rendertree.h.
    let ffi = margen_build::Ffi::new("stylecompose").dep("margen_domtree", "domtree::sys").dep("margen_rendertree", "rendertree::sys");
    let mut build = cc::Build::new();
    // This crate's sources, then the native roots of the crates below it: the render tree, animations, computed style,
    // svgdom (with the render-object headers its elements name), the HTML elements, the DOM, the CSS model, fonts, resources
    // and WTF. No page, layout engine, painting or compositing header is on the include path.
    margen_build::Native::new()
        .root(&native)
        .dep("margen_rendertree")
        .dep("margen_animtimeline")
        .dep("margen_cssstyle")
        .dep("margen_svgdom")
        .dep("margen_markdom")
        .dep("margen_domtree")
        .dep("margen_cssparse")
        .dep("margen_fontcore")
        .dep("margen_resload")
        .dep("margen_wtf")
        .configure(&mut build);
    ffi.configure(&mut build);
    build.define("BUILDING_WebCore", None);
    // WTF and PAL are linked statically, which selects the plain (non-import) form of their export macros.
    build.define("STATICALLY_LINKED_WITH_PAL", None);
    build.define("STATICALLY_LINKED_WITH_WTF", None);
    // native/sources.txt lists every translation unit the crate owns: the tree resolver, the render tree updater, the
    // document update driver and the adapters between them and the crates below. MARGEN_NATIVE_ONLY=<substring> compiles
    // only the matching ones (a quick compile check while working on the sources; linking a test needs them all).
    let only = std::env::var("MARGEN_NATIVE_ONLY").ok();
    for source in margen_build::Native::sources(&manifest) {
        if only.as_deref().map_or(true, |o| source.to_string_lossy().contains(o)) {
            build.file(source);
        }
    }
    println!("cargo:rerun-if-env-changed=MARGEN_NATIVE_ONLY");
    build.file(manifest.join("shim/stylecompose_ffi.cpp"));
    build.compile("margen_stylecompose");
    ffi.generate();

    // Dependents (links = "margen_stylecompose") read DEP_MARGEN_STYLECOMPOSE_ROOT(S) for these headers, and
    // DEP_MARGEN_STYLECOMPOSE_LIB_DIR for the directory of the static library when their own C++ calls this crate's code.
    println!("cargo:root={}", native.display());
    println!("cargo:lib_dir={}", out.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
}
