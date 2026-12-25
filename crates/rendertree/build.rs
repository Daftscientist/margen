use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");
    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());

    // The C functions are declared in include/margen/rendertree.h, which the shims include and the Rust declarations are
    // generated from.
    let ffi = margen_build::Ffi::new("rendertree").dep("margen_domtree", "domtree::sys").callback_structs(&["margen_stage_client_callbacks"]);
    let mut build = cc::Build::new();
    // This crate's sources, then the native roots of the crates below it: animations, computed style, svgdom (with the
    // render-object headers its elements name), the DOM, the CSS model, fonts, resources and WTF. No page, layout,
    // painting or compositing header is on the include path.
    margen_build::Native::new()
        .root(&native)
        .dep("margen_animtimeline")
        .dep("margen_cssstyle")
        .dep("margen_svgdom")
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
    // native/sources.txt lists every translation unit the crate owns: the renderers, the tree builder, the renderer
    // factory, the scroll model and the stage contract. MARGEN_NATIVE_ONLY=<substring> compiles only the matching ones (a
    // quick compile check while working on the sources; linking a test needs them all).
    let only = std::env::var("MARGEN_NATIVE_ONLY").ok();
    for source in margen_build::Native::sources(&manifest) {
        if only.as_deref().map_or(true, |o| source.to_string_lossy().contains(o)) {
            build.file(source);
        }
    }
    println!("cargo:rerun-if-env-changed=MARGEN_NATIVE_ONLY");
    for shim in ["document_editing_services.cpp", "render_tree_ffi.cpp", "rendertree_ffi.cpp", "standalone_render_tree.cpp"] {
        build.file(manifest.join("shim").join(shim));
    }
    build.compile("margen_rendertree");
    ffi.generate();

    // Test support, linked only by tests/gap_rules.rs (cargo_metadata(false) keeps it off the crate's own link line).
    // The code it drives needs nothing but the C++ standard library.
    cc::Build::new()
        .cpp(true)
        .std("c++20")
        .include(native.join("Source/WebCore/rendering/gaps"))
        .file(manifest.join("tests/fixture/gap_rules_fixture.cpp"))
        .cargo_metadata(false)
        .compile("margen_rendertree_gap_rules_fixture");

    // Dependents (links = "margen_rendertree") read DEP_MARGEN_RENDERTREE_ROOT(S) for these headers, and
    // DEP_MARGEN_RENDERTREE_LIB_DIR for the directory of the static library when their own C++ calls this crate's code.
    println!("cargo:root={}", native.display());
    println!("cargo:lib_dir={}", out.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
    println!("cargo:rerun-if-changed=tests/fixture");
}
