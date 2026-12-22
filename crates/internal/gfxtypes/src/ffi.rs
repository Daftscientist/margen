//! The C functions of `include/margen/gfxtypes.h` (defined in `shim/gfxtypes_ffi.cpp`), and helpers for the strings they return.

use alloc::string::String;
use core::ffi::c_char;

// The value structs under the names the crate's modules use.
pub use crate::sys::{
    margen_gfx_affine as Affine, margen_gfx_color as Color, margen_gfx_int_rect as IntRect, margen_gfx_matrix as Matrix,
    margen_gfx_point as Point, margen_gfx_rect as Rect, margen_gfx_segment as Segment, margen_gfx_transform_operation as TransformOperation,
};
pub use crate::sys::*;

/// Takes a string the shim allocated (UTF-8, `len` bytes) and frees it. `None` for a null pointer.
///
/// # Safety
/// `ptr` is null or a string returned by a `margen_gfx_*` function, of `len` bytes, not freed yet.
pub unsafe fn take_string(ptr: *mut c_char, len: usize) -> Option<String> {
    if ptr.is_null() {
        return None;
    }
    let bytes = core::slice::from_raw_parts(ptr as *const u8, len);
    let string = String::from_utf8_lossy(bytes).into_owned();
    margen_gfx_string_free(ptr);
    Some(string)
}

/// Calls a shim function that returns a string and its length.
pub fn string_from(call: impl FnOnce(*mut usize) -> *mut c_char) -> Option<String> {
    let mut len = 0;
    let ptr = call(&mut len);
    // SAFETY: every string-returning shim function returns null or a malloc'ed UTF-8 copy of `len` bytes.
    unsafe { take_string(ptr, len) }
}
