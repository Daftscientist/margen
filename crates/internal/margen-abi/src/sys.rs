//! The raw declarations of `margen/abi.h`, generated from it when the crate is built (see `margen_build::Ffi`).
//! Prefer the safe items of the crate root; these are for generated bindings that need the exact C shapes.
//!
//! The string types are this crate's own Rust types, which have the header's layout (checked in
//! `tests/abi_layout.rs`) and add ownership: `margen_str` is [`Str`], `margen_string` is [`OwnedString`] (freed
//! when dropped) and `margen_str_slice` is [`StrSlice`].
#![allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code)]

include!(concat!(env!("OUT_DIR"), "/ffi.rs"));

/// The layout of `margen_string` without the ownership of [`OwnedString`].
#[repr(C)]
#[derive(Clone, Copy, Debug)]
pub struct RawString {
    pub data: *mut core::ffi::c_char,
    pub len: usize,
}

macro_rules! optional {
    ($($name:ident: $ty:ty),* $(,)?) => {$(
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
