use std::path::{Path, PathBuf};

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let include = manifest.join("include");

    // The runtime itself: margen/abi.h implemented in C++ on top of WTF.
    let mut runtime = cpp_build(&include);
    runtime.file(manifest.join("cxx/abi.cpp"));
    runtime.compile("margen_abi");

    // The Rust declarations (src/sys.rs), generated from the header. The string types are the crate's own Rust
    // types with the header's layout, and the status codes are margen_status (int32_t) values.
    let header = std::fs::read_to_string(include.join("margen/abi.h")).expect("read margen/abi.h");
    let statuses: Vec<&str> = header
        .lines()
        .filter_map(|line| line.strip_prefix("#define "))
        .filter_map(|rest| rest.split_whitespace().next())
        .filter(|name| *name == "MARGEN_OK" || name.ends_with("_ERR") || name.ends_with("_ERROR"))
        .collect();
    margen_build::Ffi::new("abi")
        .replace("margen_str", "pub use crate::string::Str as margen_str;")
        .replace("margen_string", "pub use crate::string::OwnedString as margen_string;")
        .replace("margen_str_slice", "pub use crate::string::StrSlice as margen_str_slice;")
        .signed_macros(&statuses)
        .generate();

    // Test support, linked only by this crate's tests (cargo_metadata(false) keeps both libraries out of the
    // crate's own link line; the tests name them with #[link]). The search path is the same OUT_DIR the runtime
    // library was announced in.
    //
    // fixture.cpp: a small test interface written with margen/abi_glue.h the way generated glue is.
    let fixture_dir = manifest.join("tests/fixture");
    let mut fixture = cpp_build(&include);
    fixture.include(&fixture_dir).file(fixture_dir.join("fixture.cpp")).cargo_metadata(false);
    fixture.compile("margen_abi_test_fixture");
    // abi_test.c: the C tests, compiled as strict C11 so the header is checked as C as well.
    let mut c_tests = cc::Build::new();
    c_tests
        .std("c11")
        .include(&include)
        .include(&fixture_dir)
        .file(manifest.join("tests/c/abi_test.c"))
        .flag("-pedantic")
        .flag("-Wall")
        .flag("-Wextra")
        .warnings_into_errors(true)
        .cargo_metadata(false);
    c_tests.compile("margen_abi_c_tests");

    // Crates that export C functions include <margen/abi.h> and <margen/abi_glue.h> from here
    // (DEP_MARGEN_ABI_INCLUDE), and reach WTF's headers through DEP_MARGEN_ABI_ROOTS, published by configure().
    println!("cargo:include={}", include.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=include");
    println!("cargo:rerun-if-changed=cxx");
    println!("cargo:rerun-if-changed=tests/fixture");
    println!("cargo:rerun-if-changed=tests/c");
}

/// A C++ build with WebKit's flags, WTF's headers and the runtime's own headers.
fn cpp_build(include: &Path) -> cc::Build {
    let mut build = cc::Build::new();
    margen_build::Native::new().dep("margen_wtf").configure(&mut build);
    build.define("STATICALLY_LINKED_WITH_WTF", None).include(include);
    build
}
