use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");
    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());

    // The drawing vocabulary sits on the font classes (fontcore, for drawing a FontCascade's text, with the font values
    // and generic family names below it), the resource values (resload, for SharedBuffer and ImageObserver), the web
    // value types (webdata) and the graphics value types (gfxtypes), over WTF. No Skia, font backend, image decoder, DOM,
    // style, rendering or page header is on the include path, so a dependency on any of them fails here: the crate
    // builds and links without a rasteriser or font files.
    // The C functions are declared in include/margen/paintlist.h and, for drawing a font cascade's text,
    // include/margen/paintlist_text.h; the shims include them and the Rust declarations are generated from them.
    let ffi = margen_build::Ffi::new("paintlist").header("paintlist_text.h").dep("margen_fontcore", "fontcore::sys");
    let mut build = cc::Build::new();
    margen_build::Native::new()
        .root(&native)
        .dep("margen_fontcore")
        .dep("margen_resload")
        .dep("margen_webdata")
        .dep("margen_gfxtypes")
        .dep("margen_wtf")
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
    build.file(manifest.join("shim/paintlist_ffi.cpp"));
    build.file(manifest.join("shim/text_ffi.cpp"));
    build.compile("margen_paintlist");
    ffi.generate();

    // This crate's C++ calls fontcore's, resload's, webdata's and gfxtypes' C++. Rust links a dependency's native library only when the
    // dependent's Rust code names that crate, and nothing in src/ needs their Rust APIs, so the links are declared here,
    // next to the native code that needs them. `-bundle` keeps a single copy of each library.
    for dep in ["FONTCORE", "RESLOAD", "WEBDATA", "GFXTYPES"] {
        let dir = std::env::var(format!("DEP_MARGEN_{dep}_LIB_DIR")).expect("the crate publishes its library directory");
        println!("cargo:rustc-link-search=native={dir}");
        println!("cargo:rustc-link-lib=static:-bundle=margen_{}", dep.to_lowercase());
    }

    // Dependents (links = "margen_paintlist") read DEP_MARGEN_PAINTLIST_ROOT(S) for these headers, and
    // DEP_MARGEN_PAINTLIST_LIB_DIR for the directory of the static library when their own C++ calls this crate's code.
    println!("cargo:root={}", native.display());
    println!("cargo:lib_dir={}", out.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
}
