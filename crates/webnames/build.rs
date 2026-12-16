use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");

    let roots = margen_build::Native::new().root(&native).dep("margen_wtf");
    let mut build = cc::Build::new();
    roots.configure(&mut build);

    // The tables are WebCore code: their quoted "config.h" is WebCore's, which the base crate carries next to the
    // per-thread data and common atom strings the tables use. margen-build puts every root's WTF directories ahead
    // of its WebCore ones, and WTF has a config.h of its own, so WebCore's directory is searched first.
    let webcore = roots
        .roots()
        .into_iter()
        .map(|root| root.join("Source/WebCore"))
        .find(|dir| dir.join("config.h").is_file())
        .expect("webnames needs WebCore's config.h, ThreadGlobalData and CommonAtomStrings from margen-wtf (the base crate)");
    build.flag(format!("-iquote{}", webcore.display()));

    build.define("BUILDING_WebCore", None);
    build.define("STATICALLY_LINKED_WITH_PAL", None);
    build.define("STATICALLY_LINKED_WITH_WTF", None);
    for source in margen_build::Native::sources(&manifest) {
        build.file(source);
    }
    build.file(manifest.join("shim/webnames_ffi.cpp"));
    build.compile("margen_webnames");

    // Dependents (links = "margen_webnames") read DEP_MARGEN_WEBNAMES_ROOT(S) for these headers.
    println!("cargo:root={}", native.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
    println!("cargo:rerun-if-changed=native");
}
