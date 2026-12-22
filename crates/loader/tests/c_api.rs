// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! Runs the C tests (tests/c/loader_test.c) and the C++ tests (tests/cpp/loader_test.cpp) of the loader's C
//! interface and its C++ layer.

// Names the crate so that its library, which defines the C functions, is linked into this test.
use loader as _;

#[link(name = "margen_loader_c_tests", kind = "static")]
extern "C" {
    /// Runs every C test and returns the number of failed checks (each is printed to stderr).
    fn margen_loader_c_tests() -> std::ffi::c_int;
}

#[link(name = "margen_loader_cpp_tests", kind = "static")]
extern "C" {
    /// Runs every C++ test and returns the number of failed checks (each is printed to stderr).
    fn margen_loader_cpp_tests() -> std::ffi::c_int;
}

#[test]
fn c_tests_pass() {
    let failures = unsafe { margen_loader_c_tests() };
    assert_eq!(failures, 0, "{failures} C check(s) failed; see stderr");
}

#[test]
fn cpp_tests_pass() {
    let failures = unsafe { margen_loader_cpp_tests() };
    assert_eq!(failures, 0, "{failures} C++ check(s) failed; see stderr");
}
