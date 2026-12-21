//! The C ABI of `shim/gfxtypes_ffi.cpp`. The structs mirror the shim's; see there for the layout of each.

use std::os::raw::c_char;

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Point {
    pub x: f32,
    pub y: f32,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Rect {
    pub x: f32,
    pub y: f32,
    pub width: f32,
    pub height: f32,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct IntRect {
    pub x: i32,
    pub y: i32,
    pub width: i32,
    pub height: i32,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Color {
    pub inline_bytes: bool,
    pub space: u8,
    pub components: [f32; 4],
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Affine {
    pub values: [f64; 6],
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Matrix {
    pub values: [f64; 16],
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Segment {
    pub kind: u8,
    pub values: [f32; 8],
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct TransformOperation {
    pub kind: u8,
    pub values: [f64; 4],
}

extern "C" {
    pub fn margen_gfx_string_free(s: *mut c_char);

    pub fn margen_gfx_rect_unite(a: Rect, b: Rect) -> Rect;
    pub fn margen_gfx_rect_intersect(a: Rect, b: Rect) -> Rect;
    pub fn margen_gfx_rect_contains_point(rect: Rect, point: Point) -> bool;
    pub fn margen_gfx_rect_inflate(rect: Rect, amount: f32) -> Rect;
    pub fn margen_gfx_rect_enclosing_int_rect(rect: Rect) -> IntRect;
    pub fn margen_gfx_rect_rounded_int_rect(rect: Rect) -> IntRect;
    pub fn margen_gfx_rect_dump(rect: Rect, len: *mut usize) -> *mut c_char;
    pub fn margen_gfx_int_rect_dump(rect: IntRect, len: *mut usize) -> *mut c_char;

    pub fn margen_gfx_layout_unit_from_float(value: f32) -> i32;
    pub fn margen_gfx_layout_unit_from_float_ceil(value: f32) -> i32;
    pub fn margen_gfx_layout_unit_from_float_floor(value: f32) -> i32;
    pub fn margen_gfx_layout_unit_from_int(value: i32) -> i32;
    pub fn margen_gfx_layout_unit_to_float(raw: i32) -> f32;
    pub fn margen_gfx_layout_unit_round(raw: i32) -> i32;
    pub fn margen_gfx_layout_rect_snapped(raw: *const i32) -> IntRect;
    pub fn margen_gfx_layout_rect_enclosing_int_rect(raw: *const i32) -> IntRect;
    pub fn margen_gfx_layout_rect_dump(raw: *const i32, len: *mut usize) -> *mut c_char;
    pub fn margen_gfx_int_box_extent_dump(sides: *const i32, len: *mut usize) -> *mut c_char;

    pub fn margen_gfx_quad_contains_point(points: *const Point, point: Point) -> bool;
    pub fn margen_gfx_quad_bounding_box(points: *const Point) -> Rect;
    pub fn margen_gfx_rounded_rect_is_renderable(rect: Rect, radius_x: f32, radius_y: f32) -> bool;
    pub fn margen_gfx_region_rects(
        rects: *const IntRect,
        subtract: *const bool,
        count: usize,
        out: *mut IntRect,
        capacity: usize,
    ) -> usize;

    pub fn margen_gfx_color_space_is_valid(space: u8) -> bool;
    pub fn margen_gfx_color_space_name(space: u8, len: *mut usize) -> *mut c_char;
    pub fn margen_gfx_color_serialize_css(color: Color, len: *mut usize) -> *mut c_char;
    pub fn margen_gfx_color_serialize_html(color: Color, len: *mut usize) -> *mut c_char;
    pub fn margen_gfx_color_dump(color: Color, len: *mut usize) -> *mut c_char;
    pub fn margen_gfx_color_convert(color: Color, space: u8) -> Color;
    pub fn margen_gfx_color_with_alpha(color: Color, alpha: f32) -> Color;
    pub fn margen_gfx_color_luminance(color: Color) -> f64;
    pub fn margen_gfx_color_contrast_ratio(a: Color, b: Color) -> f64;
    pub fn margen_gfx_color_blend_source_over(backdrop: Color, source: Color) -> Color;
    pub fn margen_gfx_color_interpolate(a: Color, b: Color, method: u8, progress: f64, out: *mut Color) -> bool;

    pub fn margen_gfx_parse_composite_operator(
        name: *const c_char,
        len: usize,
        composite: *mut u8,
        blend: *mut u8,
    ) -> bool;
    pub fn margen_gfx_composite_operator_dump(composite: u8, blend: u8, len: *mut usize) -> *mut c_char;

    pub fn margen_gfx_affine_multiply(a: Affine, b: Affine) -> Affine;
    pub fn margen_gfx_affine_translate(t: Affine, x: f64, y: f64) -> Affine;
    pub fn margen_gfx_affine_scale(t: Affine, x: f64, y: f64) -> Affine;
    pub fn margen_gfx_affine_rotate(t: Affine, degrees: f64) -> Affine;
    pub fn margen_gfx_affine_inverse(t: Affine, out: *mut Affine) -> bool;
    pub fn margen_gfx_affine_map_point(t: Affine, point: Point) -> Point;
    pub fn margen_gfx_affine_map_rect(t: Affine, rect: Rect) -> Rect;
    pub fn margen_gfx_affine_dump(t: Affine, len: *mut usize) -> *mut c_char;

    pub fn margen_gfx_matrix_multiply(a: Matrix, b: Matrix) -> Matrix;
    pub fn margen_gfx_matrix_translate3d(m: Matrix, x: f64, y: f64, z: f64) -> Matrix;
    pub fn margen_gfx_matrix_scale3d(m: Matrix, x: f64, y: f64, z: f64) -> Matrix;
    pub fn margen_gfx_matrix_rotate3d(m: Matrix, x: f64, y: f64, z: f64, degrees: f64) -> Matrix;
    pub fn margen_gfx_matrix_apply_perspective(m: Matrix, distance: f64) -> Matrix;
    pub fn margen_gfx_matrix_inverse(m: Matrix, out: *mut Matrix) -> bool;
    pub fn margen_gfx_matrix_is_affine(m: Matrix) -> bool;
    pub fn margen_gfx_matrix_map_point3d(m: Matrix, point: *const f64, out: *mut f64);
    pub fn margen_gfx_matrix_map_rect(m: Matrix, rect: Rect) -> Rect;
    pub fn margen_gfx_matrix_blend(from: Matrix, to: Matrix, progress: f64) -> Matrix;
    pub fn margen_gfx_matrix_dump(m: Matrix, len: *mut usize) -> *mut c_char;
    pub fn margen_gfx_transform_list_apply(
        operations: *const TransformOperation,
        count: usize,
        out: *mut Matrix,
    ) -> bool;
    pub fn margen_gfx_transform_list_blend(
        from: *const TransformOperation,
        from_count: usize,
        to: *const TransformOperation,
        to_count: usize,
        progress: f64,
        out: *mut Matrix,
    ) -> bool;

    pub fn margen_gfx_path_bounds(
        segments: *const Segment,
        count: usize,
        exact: bool,
        bounds: *mut Rect,
        end: *mut Point,
    ) -> bool;
    pub fn margen_gfx_path_segment_dump(segment: Segment, len: *mut usize) -> *mut c_char;

    pub fn margen_gfx_unit_bezier_solve(p1x: f64, p1y: f64, p2x: f64, p2y: f64, x: f64, epsilon: f64) -> f64;
    pub fn margen_gfx_spring_solve(mass: f64, stiffness: f64, damping: f64, initial_velocity: f64, time: f64) -> f64;

    pub fn margen_gfx_preserve_aspect_ratio_transform_rect(
        align: u8,
        meet_or_slice: u8,
        destination: *mut Rect,
        source: *mut Rect,
    );
    pub fn margen_gfx_preserve_aspect_ratio_ctm(
        align: u8,
        meet_or_slice: u8,
        logical: Rect,
        physical_width: f32,
        physical_height: f32,
    ) -> Affine;
}

/// Takes a string the shim allocated (UTF-8, `len` bytes) and frees it. `None` for a null pointer.
///
/// # Safety
/// `ptr` is null or a string returned by a `margen_gfx_*` function, of `len` bytes, not freed yet.
pub unsafe fn take_string(ptr: *mut c_char, len: usize) -> Option<String> {
    if ptr.is_null() {
        return None;
    }
    let bytes = std::slice::from_raw_parts(ptr as *const u8, len);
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
