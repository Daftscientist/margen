//! Margen web API: shared runtime of the Rust wrappers (docs/BINDINGS.md, section 20).
//!
//! Part of the margen-bindgen output; copied unchanged into every generated tree.
// SPDX-License-Identifier: LGPL-2.1-or-later

#![allow(non_camel_case_types, dead_code, clippy::missing_safety_doc)]

// The crates that compile the groups are `no_std` (on `core` and `alloc`), so nothing comes from std's prelude.
use alloc::boxed::Box;
use alloc::string::String;
use alloc::vec::Vec;
use core::fmt;

/// The C declarations of `margen/abi.h` (the margen-abi crate) and `margen/common.h` that the wrappers use.
pub mod ffi {
    pub type margen_status = i32;
    pub type margen_free_fn = Option<unsafe extern "C" fn(user_data: *mut core::ffi::c_void)>;

    #[repr(C)]
    #[derive(Clone, Copy)]
    pub struct margen_str {
        pub data: *const core::ffi::c_char,
        pub len: usize,
    }

    #[repr(C)]
    #[derive(Clone, Copy)]
    pub struct margen_string {
        pub data: *mut core::ffi::c_char,
        pub len: usize,
    }

    macro_rules! optional {
        ($name:ident, $t:ty) => {
            #[repr(C)]
            #[derive(Clone, Copy)]
            pub struct $name {
                pub has_value: bool,
                pub value: $t,
            }
        };
    }
    optional!(margen_optional_bool, bool);
    optional!(margen_optional_i8, i8);
    optional!(margen_optional_u8, u8);
    optional!(margen_optional_i16, i16);
    optional!(margen_optional_u16, u16);
    optional!(margen_optional_i32, i32);
    optional!(margen_optional_u32, u32);
    optional!(margen_optional_i64, i64);
    optional!(margen_optional_u64, u64);
    optional!(margen_optional_f32, f32);
    optional!(margen_optional_f64, f64);

    macro_rules! sequence {
        ($slice:ident, $array:ident, $free:ident, $t:ty) => {
            #[repr(C)]
            #[derive(Clone, Copy)]
            pub struct $slice {
                pub items: *const $t,
                pub len: usize,
            }
            #[repr(C)]
            #[derive(Clone, Copy)]
            pub struct $array {
                pub items: *mut $t,
                pub len: usize,
            }
            extern "C" {
                pub fn $free(a: $array);
            }
        };
    }
    sequence!(margen_bool_slice, margen_bool_array, margen_bool_array_free, bool);
    sequence!(margen_i8_slice, margen_i8_array, margen_i8_array_free, i8);
    sequence!(margen_u8_slice, margen_u8_array, margen_u8_array_free, u8);
    sequence!(margen_i16_slice, margen_i16_array, margen_i16_array_free, i16);
    sequence!(margen_u16_slice, margen_u16_array, margen_u16_array_free, u16);
    sequence!(margen_i32_slice, margen_i32_array, margen_i32_array_free, i32);
    sequence!(margen_u32_slice, margen_u32_array, margen_u32_array_free, u32);
    sequence!(margen_i64_slice, margen_i64_array, margen_i64_array_free, i64);
    sequence!(margen_u64_slice, margen_u64_array, margen_u64_array_free, u64);
    sequence!(margen_f32_slice, margen_f32_array, margen_f32_array_free, f32);
    sequence!(margen_f64_slice, margen_f64_array, margen_f64_array_free, f64);

    #[repr(C)]
    #[derive(Clone, Copy)]
    pub struct margen_str_slice {
        pub items: *const margen_str,
        pub len: usize,
    }

    #[repr(C)]
    #[derive(Clone, Copy)]
    pub struct margen_string_array {
        pub items: *mut margen_string,
        pub len: usize,
    }

    extern "C" {
        pub fn margen_abi_version() -> u32;
        pub fn margen_string_free(s: margen_string);
        pub fn margen_string_array_free(a: margen_string_array);
        pub fn margen_last_error_code() -> margen_status;
        pub fn margen_last_error_name() -> margen_string;
        pub fn margen_last_error_message() -> margen_string;
        pub fn margen_release_later(handle: *mut core::ffi::c_void, release: Option<unsafe extern "C" fn(*mut core::ffi::c_void)>);
        pub fn margen_drain_release_queue() -> usize;
    }
}

/// The ABI version these wrappers were generated for.
pub const ABI_VERSION: u32 = 1;

/// Does the linked library implement the ABI these wrappers expect?
pub fn abi_matches() -> bool {
    unsafe { ffi::margen_abi_version() == ABI_VERSION }
}

/// Runs the releases queued by other threads (see docs/BINDINGS.md, section 18) and returns how many ran. Like every
/// call, it may be made from any thread.
pub fn drain_release_queue() -> usize {
    unsafe { ffi::margen_drain_release_queue() }
}

/// A failed call: the status code and the error's name and message (a DOMException, TypeError or RangeError).
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct DomException {
    pub code: i32,
    pub name: String,
    pub message: String,
}

impl fmt::Display for DomException {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        if self.message.is_empty() {
            write!(f, "{}", self.name)
        } else {
            write!(f, "{}: {}", self.name, self.message)
        }
    }
}

impl core::error::Error for DomException {}

impl DomException {
    /// The error of the last failed call on this thread.
    pub fn last(code: ffi::margen_status) -> DomException {
        unsafe {
            DomException {
                code,
                name: take_string(ffi::margen_last_error_name()).unwrap_or_default(),
                message: take_string(ffi::margen_last_error_message()).unwrap_or_default(),
            }
        }
    }
}

/// `Ok(())` for status 0, else the last error.
pub fn check(status: ffi::margen_status) -> Result<(), DomException> {
    if status == 0 {
        Ok(())
    } else {
        Err(DomException::last(status))
    }
}

/// Borrows a Rust string as a C string argument.
pub fn str_arg(s: &str) -> ffi::margen_str {
    ffi::margen_str { data: s.as_ptr().cast(), len: s.len() }
}

/// Borrows an optional Rust string (`None` is null).
pub fn opt_str_arg(s: Option<&str>) -> ffi::margen_str {
    match s {
        Some(s) => str_arg(s),
        None => ffi::margen_str { data: core::ptr::null(), len: 0 },
    }
}

/// Takes ownership of a returned C string. `None` for null.
pub unsafe fn take_string(s: ffi::margen_string) -> Option<String> {
    if s.data.is_null() {
        return None;
    }
    let bytes = core::slice::from_raw_parts(s.data as *const u8, s.len);
    let out = String::from_utf8_lossy(bytes).into_owned();
    ffi::margen_string_free(s);
    Some(out)
}

/// Copies a borrowed C string (callback arguments).
pub unsafe fn borrowed_str(s: ffi::margen_str) -> Option<String> {
    if s.data.is_null() {
        return None;
    }
    let bytes = core::slice::from_raw_parts(s.data as *const u8, s.len);
    Some(String::from_utf8_lossy(bytes).into_owned())
}

/// Takes ownership of a returned string array.
pub unsafe fn take_string_array(a: ffi::margen_string_array) -> Vec<String> {
    let mut out = Vec::with_capacity(a.len);
    for i in 0..a.len {
        let s = *a.items.add(i);
        out.push(if s.data.is_null() { String::new() } else { String::from_utf8_lossy(core::slice::from_raw_parts(s.data as *const u8, s.len)).into_owned() });
    }
    ffi::margen_string_array_free(a);
    out
}

/// Copies a returned array of plain values, then frees it.
pub unsafe fn take_array<T: Copy>(items: *mut T, len: usize, free: impl FnOnce()) -> Vec<T> {
    let out = if items.is_null() { Vec::new() } else { core::slice::from_raw_parts(items, len).to_vec() };
    free();
    out
}

/// A reference-counted handle to an engine object. Implemented by every generated interface wrapper.
///
/// # Safety
/// `Raw` must be the C handle type of the interface, and the wrapper a `#[repr(transparent)]` non-null pointer to it.
pub unsafe trait Handle: Sized {
    type Raw;
    /// Wraps a handle the caller owns one reference to. `None` for null.
    unsafe fn from_owned(raw: *mut Self::Raw) -> Option<Self>;
    /// Wraps a borrowed handle, taking a new reference.
    unsafe fn from_borrowed(raw: *mut Self::Raw) -> Option<Self>;
    fn as_raw(&self) -> *mut Self::Raw;
}

/// Releases a handle owned by the closure environment of a callback when the engine drops the callback.
pub(crate) unsafe extern "C" fn free_boxed<T>(user_data: *mut core::ffi::c_void) {
    drop(Box::from_raw(user_data as *mut T));
}

/// Keeps the C forms of nested arguments (dictionary members, union values) alive for the duration of one call.
#[derive(Default)]
pub struct Arena {
    items: Vec<Box<dyn core::any::Any>>,
}

impl Arena {
    /// Stores `value` and returns a pointer that stays valid while the arena lives.
    pub fn keep<T: 'static>(&mut self, value: T) -> *const T {
        let b = Box::new(value);
        let p: *const T = &*b;
        self.items.push(b);
        p
    }
    /// Stores a vector and returns its items pointer and length.
    pub fn keep_vec<T: 'static>(&mut self, value: Vec<T>) -> (*const T, usize) {
        let len = value.len();
        let p = self.keep(value);
        (unsafe { (*p).as_ptr() }, len)
    }
}
