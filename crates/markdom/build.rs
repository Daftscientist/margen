use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");

    // The C functions are declared in include/margen/markdom.h, which the shim includes and the Rust declarations are
    // generated from.
    let ffi = margen_build::Ffi::new("markdom").dep("margen_domtree", "domtree::sys");
    let mut build = cc::Build::new();
    // This crate's sources, then the native roots of the crates below it (the DOM, the css model with the name tables, the HTML tokenizer, WTF).
    margen_build::Native::new().root(&native).dep("margen_domtree").dep("margen_cssparse").dep("margen_htmlparse").dep("margen_wtf").configure(&mut build);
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
    build.file(manifest.join("shim/markdom_ffi.cpp"));
    build.compile("margen_markdom");
    ffi.generate();
    // The XML parser is libxml2's (XMLDocumentParserLibxml2.cpp; margen-build already puts its headers on the include path). It links after
    // this crate's static library, which calls it.
    pkg_config::Config::new().probe("libxml-2.0").unwrap_or_else(|e| panic!("markdom needs the development files of libxml-2.0 (found with pkg-config): {e}"));

    println!("cargo:root={}", native.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
}
