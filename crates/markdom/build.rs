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
    // The engine compiles for the Skia port (`USE(SKIA)`), but no header this crate reaches names a Skia type, so no
    // Skia header is on the include path and the crate links no Skia.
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
    // The web API of the HTML elements (docs/BINDINGS.md, the `html` group): the C functions of margen/html.h, generated
    // by margen-bindgen into webapi/. They build on the DOM core's (domtree's webapi/: margen/dom.h, glue/dom.h and the
    // runtime every group shares) and on margen-abi's conventions (margen/abi.h, margen/abi_glue.h).
    let webapi = manifest.join("webapi");
    let dom_webapi = PathBuf::from(std::env::var("DEP_MARGEN_DOMTREE_WEBAPI").expect("domtree publishes its web API include root"));
    let abi_include = PathBuf::from(std::env::var("DEP_MARGEN_ABI_INCLUDE").expect("margen-abi publishes its include directory"));
    build.include(&webapi).include(&dom_webapi).include(&abi_include);
    build.file(webapi.join("glue/html.cpp"));
    build.compile("margen_markdom");
    ffi.generate();
    // The XML parser is libxml2's (XMLDocumentParserLibxml2.cpp; margen-build already puts its headers on the include path). It links after
    // this crate's static library, which calls it.
    pkg_config::Config::new().probe("libxml-2.0").unwrap_or_else(|e| panic!("markdom needs the development files of libxml-2.0 (found with pkg-config): {e}"));

    println!("cargo:root={}", native.display());
    // The web API's include root: margen/html.h for C, glue/html.h for the glue of the groups above
    // (DEP_MARGEN_MARKDOM_WEBAPI).
    println!("cargo:webapi={}", webapi.display());
    println!("cargo:rerun-if-changed=webapi");
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
}
