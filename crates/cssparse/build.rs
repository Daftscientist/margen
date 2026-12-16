use std::collections::HashSet;
use std::path::{Path, PathBuf};

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");

    let mut build = cc::Build::new();
    margen_build::Native::new().root(&native).dep("margen_webnames").dep("margen_wtf").configure(&mut build);
    build.define("BUILDING_WebCore", None);
    // The engine compiles with Skia types in its graphics headers (`USE(SKIA)`); the crate vendors those headers only and links no Skia.
    for (name, value) in [
        ("SK_ASSUME_GL", Some("0")),
        ("SK_ASSUME_GL_ES", Some("1")),
        ("SK_ASSUME_WEBGL", Some("0")),
        ("SK_DISABLE_LEGACY_GL_MAKE_NATIVE_INTERFACE", None),
        ("SK_DISABLE_LEGACY_IMAGE_READBUFFER", None),
        ("SK_DISABLE_LEGACY_INIT_DECODERS", None),
        ("SK_DISABLE_LEGACY_PNG_WRITEBUFFER", None),
        ("SK_DISABLE_TRACING", None),
        ("SK_DISABLE_WEBGL_INTERFACE", None),
        ("SK_ENABLE_PRECOMPILE", None),
        ("SK_R32_SHIFT", Some("16")),
        ("SK_RELEASE", None),
        ("STATICALLY_LINKED_WITH_PAL", None),
        ("STATICALLY_LINKED_WITH_WTF", None),
    ] {
        build.define(name, value);
    }
    // The name tables and QualifiedName belong to the webnames crate, which compiles them. native/ still lists its
    // own copies of them until it is regenerated without them; they are skipped here so that each file is
    // compiled by exactly one crate.
    let webnames_root = PathBuf::from(std::env::var_os("DEP_MARGEN_WEBNAMES_ROOT").expect("DEP_MARGEN_WEBNAMES_ROOT"));
    let lower = sources_owned_by(&webnames_root);
    for source in margen_build::Native::sources(&manifest) {
        let relative = source.strip_prefix(&native).unwrap_or(&source);
        if !lower.contains(relative) {
            build.file(source);
        }
    }
    build.file(manifest.join("shim/cssparse_ffi.cpp"));
    build.compile("margen_cssparse");

    println!("cargo:root={}", native.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
    println!("cargo:rerun-if-changed=native");
}

/// The translation units a lower crate compiles, as paths relative to its native root: its `native/sources.txt`
/// lists them relative to the crate directory (`native/Source/...`).
fn sources_owned_by(native_root: &Path) -> HashSet<PathBuf> {
    let list = native_root.join("sources.txt");
    std::fs::read_to_string(&list)
        .unwrap_or_else(|e| panic!("{}: {e}", list.display()))
        .lines()
        .filter_map(|line| line.trim().strip_prefix("native/"))
        .map(PathBuf::from)
        .collect()
}
