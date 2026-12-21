use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");

    // The C functions are declared in include/margen/rendertree.h, which the shim includes and the Rust declarations are
    // generated from.
    let ffi = margen_build::Ffi::new("rendertree").callback_structs(&["margen_stage_client_callbacks"]);
    let mut build = cc::Build::new();
    // This crate's sources, then the native roots of the crates below it: svgdom (LayoutAttachment.h and RenderStageServices.h, see
    // Cargo.toml), WTF (margen-wtf), and config.h, LayoutUnit.h and the export macros (cssparse).
    margen_build::Native::new().root(&native).dep("margen_svgdom").dep("margen_cssparse").dep("margen_wtf").configure(&mut build);
    ffi.configure(&mut build);
    build.define("BUILDING_WebCore", None);
    // WTF and PAL are linked statically, which selects the plain (non-import) form of their export macros.
    build.define("STATICALLY_LINKED_WITH_PAL", None);
    build.define("STATICALLY_LINKED_WITH_WTF", None);
    for source in margen_build::Native::sources(&manifest) {
        build.file(source);
    }
    build.file(manifest.join("shim/rendertree_ffi.cpp"));
    build.compile("margen_rendertree");
    ffi.generate();

    // Dependents (links = "margen_rendertree") read DEP_MARGEN_RENDERTREE_ROOT(S) to include these headers.
    println!("cargo:root={}", native.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
}
