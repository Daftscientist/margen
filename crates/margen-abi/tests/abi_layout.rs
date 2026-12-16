//! The version query and the shapes of the shared types, checked against the header.
use margen_abi::sys::{self, margen_optional_bool, margen_optional_f64, margen_optional_i32};
use margen_abi::{OwnedString, Str, StrSlice};
use std::mem::{align_of, size_of};

#[test]
fn version_matches_the_header() {
    assert_eq!(margen_abi::abi_version(), margen_abi::ABI_VERSION);
    assert_eq!(margen_abi::check_abi_version(), Ok(()));
    let header = std::fs::read_to_string(concat!(env!("CARGO_MANIFEST_DIR"), "/include/margen/abi.h")).unwrap();
    let defined = header
        .lines()
        .find_map(|line| line.strip_prefix("#define MARGEN_ABI_VERSION "))
        .expect("abi.h defines MARGEN_ABI_VERSION");
    assert_eq!(defined.trim().parse::<u32>().unwrap(), margen_abi::ABI_VERSION);
}

#[test]
fn version_mismatch_reads_clearly() {
    let mismatch = margen_abi::AbiVersionMismatch { expected: 2, linked: 1 };
    assert_eq!(mismatch.to_string(), "Margen ABI version mismatch: bindings expect 2, library has 1");
}

#[test]
fn string_types_are_pointer_and_length() {
    for (size, align) in [
        (size_of::<Str<'_>>(), align_of::<Str<'_>>()),
        (size_of::<OwnedString>(), align_of::<OwnedString>()),
        (size_of::<StrSlice<'_>>(), align_of::<StrSlice<'_>>()),
        (size_of::<sys::RawString>(), align_of::<sys::RawString>()),
        (size_of::<sys::margen_string_array>(), align_of::<sys::margen_string_array>()),
    ] {
        assert_eq!((size, align), (2 * size_of::<usize>(), align_of::<usize>()));
    }
}

#[test]
fn optional_values() {
    assert_eq!(margen_optional_i32::from(Some(7)), margen_optional_i32 { has_value: true, value: 7 });
    assert_eq!(margen_optional_i32::from(None), margen_optional_i32 { has_value: false, value: 0 });
    assert_eq!(Option::<f64>::from(margen_optional_f64 { has_value: true, value: 1.5 }), Some(1.5));
    assert_eq!(Option::<bool>::from(margen_optional_bool { has_value: false, value: true }), None);
    assert_eq!(size_of::<margen_optional_f64>(), 16);
    assert_eq!(size_of::<margen_optional_bool>(), 2);
}
