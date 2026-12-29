// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let include = manifest.join("include");
    let abi_include = PathBuf::from(std::env::var("DEP_MARGEN_ABI_INCLUDE").expect("margen-abi publishes its include directory"));

    // The C interface, include/margen/loader.h, is defined in Rust (src/ffi.rs), as margen-platform's is. The C and C++
    // tests below call it through the header.
    let engine = std::env::var_os("CARGO_FEATURE_ENGINE").is_some();
    if engine {
        // The engine side (shim/HostResourceRequester.cpp), compiled against the DOM, the CSS model, the cached
        // resources and WTF. The crate that attaches it to a document includes shim/HostResourceRequester.h from
        // DEP_MARGEN_LOADER_SHIM.
        let mut build = engine_build(&manifest, &include, &abi_include);
        build.file(manifest.join("shim/HostResourceRequester.cpp"));
        build.compile("margen_loader_engine");

        // The engine tests' fixture: C++ that makes documents and asks the requester as WebKit's elements do.
        let mut fixture = engine_build(&manifest, &include, &abi_include);
        fixture.file(manifest.join("tests/fixture/engine_fixture.cpp")).cargo_metadata(false);
        fixture.compile("margen_loader_engine_fixture");
        println!("cargo:shim={}", manifest.join("shim").display());
        println!("cargo:rerun-if-changed=shim");
        println!("cargo:rerun-if-changed=tests/fixture");
    }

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
    if !engine {
        // Without the engine nothing else publishes the crate's root, which the `links` key expects.
        println!("cargo:roots={}", manifest.join("shim").display());
    }

    // Crates and hosts that use the C interface include <margen/loader.h> from here (DEP_MARGEN_LOADER_INCLUDE).
    println!("cargo:include={}", include.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=include");
    println!("cargo:rerun-if-changed=tests/c");
    println!("cargo:rerun-if-changed=tests/cpp");
}

/// A C++ build with WebKit's flags and the headers of the crates the engine side uses.
fn engine_build(manifest: &std::path::Path, include: &std::path::Path, abi_include: &std::path::Path) -> cc::Build {
    let mut build = cc::Build::new();
    margen_build::Native::new()
        .root(manifest.join("shim"))
        .dep("margen_cssstyle")
        .dep("margen_domtree")
        .dep("margen_cssparse")
        .dep("margen_wtf")
        .configure(&mut build);
    build.include(manifest.join("shim")).include(include).include(abi_include);
    build.define("BUILDING_WebCore", None);
    build.define("STATICALLY_LINKED_WITH_PAL", None);
    build.define("STATICALLY_LINKED_WITH_WTF", None);
    build
}
