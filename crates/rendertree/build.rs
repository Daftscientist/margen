use std::path::PathBuf;

/// The translation units this build compiles, out of native/sources.txt (see `main`).
const CARGO_BUILT: [&str; 1] = ["native/Source/WebCore/rendering/stage/RenderStageServices.cpp"];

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
    // native/sources.txt lists every translation unit the crate owns: the stage contract and the render tree itself
    // (renderers, the tree builder, the renderer factory, hit testing, the dump). The engine job builds all of them.
    // This build compiles the stage contract only: the renderer files still include headers that no crate owns yet
    // and headers of the layout and paint halves (unclaimed-headers.tsv and upper-headers.tsv, checked by
    // tests/boundary.rs), so they cannot be compiled from the crates alone yet. When both lists are empty, this
    // filter goes and the build compiles the whole list.
    for source in margen_build::Native::sources(&manifest) {
        if CARGO_BUILT.iter().any(|unit| source.ends_with(unit)) {
            build.file(source);
        }
    }
    build.file(manifest.join("shim/rendertree_ffi.cpp"));
    build.compile("margen_rendertree");
    ffi.generate();

    // Dependents (links = "margen_rendertree") read DEP_MARGEN_RENDERTREE_ROOT(S) to include these headers.
    println!("cargo:root={}", native.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
}
