// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let include = manifest.join("include");
    let abi_include = PathBuf::from(std::env::var("DEP_MARGEN_ABI_INCLUDE").expect("margen-abi publishes its include directory"));

    // The C interface, include/margen/loader.h, is defined in Rust (src/ffi.rs), so nothing of the crate itself is
    // compiled here (as in margen-platform). The C and C++ tests below call it through the header.

    // Test support, linked only by this crate's tests (cargo_metadata(false) keeps it off the crate's own link line;
    // the tests name it with #[link]). The C test is strict C11, so the header is checked as C; the C++ test uses the
    // header-only C++ layer, margen/loader.hpp, as C++20.
    let mut c_tests = cc::Build::new();
    c_tests
        .std("c11")
        .include(&include)
        .include(&abi_include)
        .file(manifest.join("tests/c/loader_test.c"))
        .flag("-pedantic")
        .flag("-Wall")
        .flag("-Wextra")
        .warnings_into_errors(true)
        .cargo_metadata(false);
    c_tests.compile("margen_loader_c_tests");
    let mut cpp_tests = cc::Build::new();
    cpp_tests
        .cpp(true)
        .std("c++20")
        .include(&include)
        .include(&abi_include)
        .file(manifest.join("tests/cpp/loader_test.cpp"))
        .flag("-Wall")
        .flag("-Wextra")
        .warnings_into_errors(true)
        .cargo_metadata(false);
    cpp_tests.compile("margen_loader_cpp_tests");
    // The crate has no native library of its own, so nothing else puts OUT_DIR on the search path the tests link with.
    println!("cargo:rustc-link-search=native={}", std::env::var("OUT_DIR").unwrap());

    // Crates and hosts that use the C interface include <margen/loader.h> from here (DEP_MARGEN_LOADER_INCLUDE).
    println!("cargo:include={}", include.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=include");
    println!("cargo:rerun-if-changed=tests/c");
    println!("cargo:rerun-if-changed=tests/cpp");
}
