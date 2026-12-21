//! Publishes the directory of the C header, `include/margen/platform.h`, to the crates that depend on this one
//! (`DEP_MARGEN_PLATFORM_INCLUDE`), with the definition the engine's C++ is compiled with when it uses this crate
//! (`DEP_MARGEN_PLATFORM_DEFINES`). Nothing is compiled: the C functions the header declares are the Rust functions
//! in `src/ffi.rs`.

fn main() {
    let manifest = std::path::PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    println!("cargo:include={}", manifest.join("include").display());
    // WTF's headers depend on it (wtf/PlatformUse.h): with it, WTF takes threads, locks, clocks, pages, stack
    // bounds and random bytes from this crate instead of the operating system. A crate that includes WTF gets it
    // together with this include directory, through margen-build.
    println!("cargo:defines=USE_MARGEN_PLATFORM=1");
    println!("cargo:rerun-if-changed=include");
    println!("cargo:rerun-if-changed=build.rs");
}
