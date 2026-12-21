use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");
    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());

    // The Skia paint backend sits on the drawing vocabulary (paintlist, with resload, webdata and gfxtypes below it),
    // the font layer (textshape, for glyph runs and the font render options), the decoded frame of the image layer
    // (imgcodec, whose frames the backend makes drawable) and Skia's headers (margen-skia). No CSS, DOM, style,
    // rendering, page, compositing or GPU header is on the include path, so a source that reaches one of them fails
    // here.
    // The C functions are declared in include/margen/pixpaint.h, which the shim includes and the Rust declarations are
    // generated from.
    let ffi = margen_build::Ffi::new("pixpaint").dep("margen_paintlist", "paintlist::sys");
    let mut build = cc::Build::new();
    margen_build::Native::new()
        .root(&native)
        .dep("margen_imgcodec")
        .dep("margen_textshape")
        .dep("margen_paintlist")
        .dep("margen_gfxtypes")
        .dep("margen_wtf")
        .headers("margen_skia")
        .configure(&mut build);
    ffi.configure(&mut build);
    build.define("BUILDING_WebCore", None);
    build.define("STATICALLY_LINKED_WITH_PAL", None);
    build.define("STATICALLY_LINKED_WITH_WTF", None);
    // MARGEN_NATIVE_ONLY=<substring> compiles only the matching translation units (a quick compile check while working on the
    // sources; linking a test needs them all).
    let only = std::env::var("MARGEN_NATIVE_ONLY").ok();
    for source in margen_build::Native::sources(&manifest) {
        if only.as_deref().map_or(true, |o| source.to_string_lossy().contains(o)) {
            build.file(source);
        }
    }
    println!("cargo:rerun-if-env-changed=MARGEN_NATIVE_ONLY");
    build.file(manifest.join("shim/pixpaint_ffi.cpp"));
    build.compile("margen_pixpaint");
    ffi.generate();

    // Dependents (links = "margen_pixpaint") read DEP_MARGEN_PIXPAINT_ROOT(S) for these headers, and
    // DEP_MARGEN_PIXPAINT_LIB_DIR for the directory of the static library when their own C++ calls this crate's code.
    println!("cargo:root={}", native.display());
    println!("cargo:lib_dir={}", out.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
}
