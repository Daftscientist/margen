//! The raw declarations of `margen/abi.h`, one for one. Prefer the safe items of the crate root; these are for
//! generated bindings that need the exact C shapes.
#![allow(non_camel_case_types)]

use std::ffi::{c_char, c_void};

use crate::string::{OwnedString, Str, StrSlice};

/// `margen_status`: `MARGEN_OK` (0) or an error code (see [`crate::ErrorCode`]).
pub type margen_status = i32;

/// `MARGEN_OK`.
pub const MARGEN_OK: margen_status = 0;

/// `MARGEN_ABI_VERSION` of the header these declarations were written from.
pub const MARGEN_ABI_VERSION: u32 = 1;

/// `margen_str`: a borrowed UTF-8 string (in Rust, [`Str`]).
pub type margen_str<'a> = Str<'a>;

/// `margen_string`: an owned UTF-8 string (in Rust, [`OwnedString`], which frees itself).
pub type margen_string = OwnedString;

/// `margen_str_slice`: a borrowed list of borrowed strings (in Rust, [`StrSlice`]).
pub type margen_str_slice<'a> = StrSlice<'a>;

/// `margen_string_array`: an owned array of owned strings, freed with [`margen_string_array_free`].
#[repr(C)]
#[derive(Debug)]
pub struct margen_string_array {
    pub items: *mut RawString,
    pub len: usize,
}

/// The layout of `margen_string` without the ownership of [`OwnedString`], for the items of an array.
#[repr(C)]
#[derive(Clone, Copy, Debug)]
pub struct RawString {
    pub data: *mut c_char,
    pub len: usize,
}

/// `margen_free_fn`: frees a callback's user data.
pub type margen_free_fn = Option<unsafe extern "C" fn(user_data: *mut c_void)>;

/// `margen_release_fn`: releases a handle given as an untyped pointer.
pub type margen_release_fn = unsafe extern "C" fn(handle: *mut c_void);

macro_rules! optional {
    ($($name:ident: $ty:ty),* $(,)?) => {$(
        #[doc = concat!("`", stringify!($name), "`: a nullable `", stringify!($ty), "`.")]
        #[repr(C)]
        #[derive(Clone, Copy, Debug, Default, PartialEq)]
        pub struct $name {
            pub has_value: bool,
            pub value: $ty,
        }

        impl From<Option<$ty>> for $name {
            fn from(value: Option<$ty>) -> Self {
                match value {
                    Some(value) => Self { has_value: true, value },
                    None => Self::default(),
                }
            }
        }

        impl From<$name> for Option<$ty> {
            fn from(value: $name) -> Self {
                value.has_value.then_some(value.value)
            }
        }
    )*};
}

optional! {
    margen_optional_bool: bool,
    margen_optional_i8: i8,
    margen_optional_u8: u8,
    margen_optional_i16: i16,
    margen_optional_u16: u16,
    margen_optional_i32: i32,
    margen_optional_u32: u32,
    margen_optional_i64: i64,
    margen_optional_u64: u64,
    margen_optional_f32: f32,
    margen_optional_f64: f64,
}

extern "C" {
    pub fn margen_abi_version() -> u32;

    pub fn margen_string_free(string: RawString);
    pub fn margen_string_array_free(array: margen_string_array);

    pub fn margen_status_name(status: margen_status) -> *const c_char;
    pub fn margen_status_from_name(name: Str<'_>) -> margen_status;
    pub fn margen_last_error_code() -> margen_status;
    pub fn margen_last_error_name() -> margen_string;
    pub fn margen_last_error_message() -> margen_string;
    pub fn margen_set_last_error(status: margen_status, message: Str<'_>) -> margen_status;

    pub fn margen_init_document_thread() -> bool;
    pub fn margen_is_document_thread() -> bool;
    pub fn margen_release_later(handle: *mut c_void, release: margen_release_fn);
    pub fn margen_drain_release_queue() -> usize;
}
