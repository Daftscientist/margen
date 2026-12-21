//! Runs the C tests in tests/c/abi_test.c: the runtime used from C exactly as a C program would.
mod common;

#[link(name = "margen_abi_c_tests", kind = "static")]
extern "C" {
    /// Runs every C test and returns the number of failed checks (each is printed to stderr).
    fn margen_abi_c_tests() -> std::ffi::c_int;
}

#[test]
fn c_tests_pass() {
    // The C tests make the calling thread the document thread themselves; run them on the shared one.
    let failures = common::on_document_thread(|| unsafe { margen_abi_c_tests() });
    assert_eq!(failures, 0, "{failures} C check(s) failed; see stderr");
}
