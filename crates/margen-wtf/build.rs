use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");

    let mut build = cc::Build::new();
    margen_build::Native::new().root(&native).configure(&mut build);
    build.define("BUILDING_WTF", None);
    for source in margen_build::Native::sources(&manifest) {
        build.file(source);
    }
    // Allocator shim: the system allocator replaces bmalloc/libpas, which are not part of this crate.
    build.file(manifest.join("shim/allocator_shim.cpp"));
    // C entry points of the host-driven run loop, wrapped by src/host_loop.rs.
    build.file(manifest.join("src/host_loop.cpp"));
    build.compile("margen_wtf");

    // Platform libraries WTF's GLib/ICU layer needs.
    for lib in ["glib-2.0", "gio-2.0", "gobject-2.0"] {
        pkg_config::probe_library(lib).unwrap_or_else(|e| panic!("{lib}: {e}"));
    }
    for lib in ["icu-uc", "icu-i18n"] {
        pkg_config::probe_library(lib).unwrap_or_else(|e| panic!("{lib}: {e}"));
    }
    println!("cargo:rustc-link-lib=atomic");
    println!("cargo:rustc-link-lib=pthread");

    // Dependents (links = "margen_wtf") read DEP_MARGEN_WTF_ROOT to include these headers.
    println!("cargo:root={}", native.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
    println!("cargo:rerun-if-changed=src/host_loop.cpp");
    println!("cargo:rerun-if-changed=native");
}
