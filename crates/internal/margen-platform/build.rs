//! Publishes the directory of the C header, `include/margen/platform.h`, to the crates that depend on this one
//! (`DEP_MARGEN_PLATFORM_INCLUDE`). Nothing is compiled: the C functions the header declares are the Rust functions
//! in `src/ffi.rs`.

fn main() {
    let manifest = std::path::PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    println!("cargo:include={}", manifest.join("include").display());
    println!("cargo:rerun-if-changed=include");
    println!("cargo:rerun-if-changed=build.rs");
}
