/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * margen/gfxtypes.h: the C functions of the . crate.
 *
 * WebCore's graphics value types: geometry, colours, transforms, path segments, timing curves and the SVG
 * aspect-ratio fitting (shim/gfxtypes_ffi.cpp). Every function computes with the engine's own code; values
 * cross as the plain structs below. Strings come back as UTF-8 with their length in `*length`; free them with
 * margen_gfx_string_free().
 *
 * Nothing here uses atom strings or other per-thread engine state, so the functions may be called from any
 * thread.
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_GFXTYPES_H
#define MARGEN_GFXTYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==== Values ============================================================================================== */

typedef struct margen_gfx_point {
    float x;
    float y;
} margen_gfx_point;

typedef struct margen_gfx_rect {
    float x;
    float y;
    float width;
    float height;
} margen_gfx_rect;

typedef struct margen_gfx_int_rect {
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;
} margen_gfx_int_rect;

/*
 * A colour: `inline_bytes` set means an 8-bit sRGB colour (WebCore keeps those inline, and they serialize as
 * rgb()/rgba()); otherwise `space` is a WebCore::ColorSpace and `components` are its four float components, the
 * last one alpha.
 */
typedef struct margen_gfx_color {
    bool inline_bytes;
    uint8_t space;
    float components[4];
} margen_gfx_color;

/* a b c d e f, as AffineTransform orders them: x' = a*x + c*y + e, y' = b*x + d*y + f. */
typedef struct margen_gfx_affine {
    double values[6];
} margen_gfx_affine;

/* m11 m12 m13 m14 m21 ... m44, as TransformationMatrix names them (row-major in its notation; points are row vectors). */
typedef struct margen_gfx_matrix {
    double values[16];
} margen_gfx_matrix;

/* One path segment. `kind` picks the PathSegment alternative; the meaning of `values` depends on it (see src/path.rs). */
typedef struct margen_gfx_segment {
    uint8_t kind;
    float values[8];
} margen_gfx_segment;

/* One transform function of a CSS-style transform list. */
typedef struct margen_gfx_transform_operation {
    uint8_t kind;
    double values[4];
} margen_gfx_transform_operation;

/* ==== Functions =========================================================================================== */

/* Frees a string returned by a margen_gfx_* function. */
void margen_gfx_string_free(char* string);

margen_gfx_rect margen_gfx_rect_unite(margen_gfx_rect a, margen_gfx_rect b);

margen_gfx_rect margen_gfx_rect_intersect(margen_gfx_rect a, margen_gfx_rect b);

bool margen_gfx_rect_contains_point(margen_gfx_rect rect, margen_gfx_point point);

margen_gfx_rect margen_gfx_rect_inflate(margen_gfx_rect rect, float amount);

margen_gfx_int_rect margen_gfx_rect_enclosing_int_rect(margen_gfx_rect rect);

margen_gfx_int_rect margen_gfx_rect_rounded_int_rect(margen_gfx_rect rect);

char* margen_gfx_rect_dump(margen_gfx_rect rect, size_t* length);

char* margen_gfx_int_rect_dump(margen_gfx_int_rect rect, size_t* length);

/*
 * LayoutUnit is a 1/64 fixed-point number; it crosses as its raw value.
 */
int32_t margen_gfx_layout_unit_from_float(float value);

int32_t margen_gfx_layout_unit_from_float_ceil(float value);

int32_t margen_gfx_layout_unit_from_float_floor(float value);

int32_t margen_gfx_layout_unit_from_int(int32_t value);

float margen_gfx_layout_unit_to_float(int32_t raw);

int32_t margen_gfx_layout_unit_round(int32_t raw);

/*
 * A LayoutRect from raw LayoutUnit values (x, y, width, height).
 */
margen_gfx_int_rect margen_gfx_layout_rect_snapped(const int32_t raw[4]);

margen_gfx_int_rect margen_gfx_layout_rect_enclosing_int_rect(const int32_t raw[4]);

char* margen_gfx_layout_rect_dump(const int32_t raw[4], size_t* length);

/*
 * Four sides, top right bottom left, as BoxExtent stores them.
 */
char* margen_gfx_int_box_extent_dump(const int32_t sides[4], size_t* length);

/*
 * A quad from four points (p1..p4).
 */
bool margen_gfx_quad_contains_point(const margen_gfx_point points[4], margen_gfx_point point);

margen_gfx_rect margen_gfx_quad_bounding_box(const margen_gfx_point points[4]);

/*
 * Rounded rectangle with one radius for every corner (x and y radii).
 */
bool margen_gfx_rounded_rect_is_renderable(margen_gfx_rect rect, float radius_x, float radius_y);

/*
 * A region built from `count` rectangles, each united (`subtract` false) or subtracted (`subtract` true) in order.
 * Writes up to `capacity` of the region's disjoint rectangles to `out` and returns how many it has.
 */
size_t margen_gfx_region_rects(const margen_gfx_int_rect* rects, const bool* subtract, size_t count, margen_gfx_int_rect* out, size_t capacity);

bool margen_gfx_color_space_is_valid(uint8_t space);

char* margen_gfx_color_space_name(uint8_t space, size_t* length);

char* margen_gfx_color_serialize_css(margen_gfx_color color, size_t* length);

char* margen_gfx_color_serialize_html(margen_gfx_color color, size_t* length);

char* margen_gfx_color_dump(margen_gfx_color color, size_t* length);

/*
 * The colour's resolved components converted to `space` (WebCore::ColorSpace), with alpha last.
 */
margen_gfx_color margen_gfx_color_convert(margen_gfx_color color, uint8_t space);

margen_gfx_color margen_gfx_color_with_alpha(margen_gfx_color color, float alpha);

double margen_gfx_color_luminance(margen_gfx_color color);

double margen_gfx_color_contrast_ratio(margen_gfx_color a, margen_gfx_color b);

margen_gfx_color margen_gfx_color_blend_source_over(margen_gfx_color backdrop, margen_gfx_color source);

/*
 * Interpolates from `a` to `b` (`progress` 0..1) the way CSS color-mix() and gradients do, in one of the
 * rectangular interpolation spaces: 0 sRGB, 1 linear sRGB, 2 OKLab, 3 Lab, 4 XYZ D65; premultiplied alpha.
 */
bool margen_gfx_color_interpolate(margen_gfx_color a, margen_gfx_color b, uint8_t method, double progress, margen_gfx_color* out);

/*
 * Parses a canvas composite/blend operator name. Returns false for an unknown name.
 */
bool margen_gfx_parse_composite_operator(const char* name, size_t length, uint8_t* composite_operator, uint8_t* blend_mode);

char* margen_gfx_composite_operator_dump(uint8_t composite_operator, uint8_t blend_mode, size_t* length);

margen_gfx_affine margen_gfx_affine_multiply(margen_gfx_affine a, margen_gfx_affine b);

margen_gfx_affine margen_gfx_affine_translate(margen_gfx_affine t, double x, double y);

margen_gfx_affine margen_gfx_affine_scale(margen_gfx_affine t, double x, double y);

margen_gfx_affine margen_gfx_affine_rotate(margen_gfx_affine t, double degrees);

bool margen_gfx_affine_inverse(margen_gfx_affine t, margen_gfx_affine* out);

margen_gfx_point margen_gfx_affine_map_point(margen_gfx_affine t, margen_gfx_point point);

margen_gfx_rect margen_gfx_affine_map_rect(margen_gfx_affine t, margen_gfx_rect rect);

char* margen_gfx_affine_dump(margen_gfx_affine t, size_t* length);

margen_gfx_matrix margen_gfx_matrix_multiply(margen_gfx_matrix a, margen_gfx_matrix b);

margen_gfx_matrix margen_gfx_matrix_translate3d(margen_gfx_matrix m, double x, double y, double z);

margen_gfx_matrix margen_gfx_matrix_scale3d(margen_gfx_matrix m, double x, double y, double z);

/*
 * Rotation by `degrees` about the axis (x, y, z), without the engine's snapping of multiples of 90 degrees.
 */
margen_gfx_matrix margen_gfx_matrix_rotate3d(margen_gfx_matrix m, double x, double y, double z, double degrees);

margen_gfx_matrix margen_gfx_matrix_apply_perspective(margen_gfx_matrix m, double distance);

bool margen_gfx_matrix_inverse(margen_gfx_matrix m, margen_gfx_matrix* out);

bool margen_gfx_matrix_is_affine(margen_gfx_matrix m);

void margen_gfx_matrix_map_point3d(margen_gfx_matrix m, const double point[3], double out[3]);

margen_gfx_rect margen_gfx_matrix_map_rect(margen_gfx_matrix m, margen_gfx_rect rect);

/*
 * Interpolates from `from` to `to` (`progress` 0..1) by decomposing both, as CSS transitions do for matrices.
 */
margen_gfx_matrix margen_gfx_matrix_blend(margen_gfx_matrix from, margen_gfx_matrix to, double progress);

char* margen_gfx_matrix_dump(margen_gfx_matrix m, size_t* length);

/*
 * The matrix of a transform list (its functions applied in order). The functions take absolute lengths only, so no
 * reference box is needed.
 */
bool margen_gfx_transform_list_apply(const margen_gfx_transform_operation* operations, size_t count, margen_gfx_matrix* out);

/*
 * Blends two transform lists at `progress` (0..1) as a CSS transition does, then applies the result.
 */
bool margen_gfx_transform_list_blend(const margen_gfx_transform_operation* from, size_t from_count, const margen_gfx_transform_operation* to, size_t to_count, double progress, margen_gfx_matrix* out);

/*
 * Runs the segments the way a path stream does (each segment starts where the previous one ended) and reports the
 * exact bounds (`exact` true) or the fast bounds that include control points, and the end point.
 */
bool margen_gfx_path_bounds(const margen_gfx_segment* segments, size_t count, bool exact, margen_gfx_rect* bounds, margen_gfx_point* end_point);

char* margen_gfx_path_segment_dump(margen_gfx_segment raw, size_t* length);

double margen_gfx_unit_bezier_solve(double p1x, double p1y, double p2x, double p2y, double x, double epsilon);

double margen_gfx_spring_solve(double mass, double stiffness, double damping, double initial_velocity, double time);

/*
 * Fits `source` into `destination` as preserveAspectRatio `align` (1 none ... 10 xMaxYMax) and `meetOrSlice` (1 meet,
 * 2 slice) say; both rectangles are updated in place.
 */
void margen_gfx_preserve_aspect_ratio_transform_rect(uint8_t align, uint8_t meet_or_slice, margen_gfx_rect* destination, margen_gfx_rect* source);

/*
 * The viewBox transform: maps the logical rectangle (the viewBox) onto a viewport of `physicalWidth` x `physicalHeight`.
 */
margen_gfx_affine margen_gfx_preserve_aspect_ratio_ctm(uint8_t align, uint8_t meet_or_slice, margen_gfx_rect logical, float physical_width, float physical_height);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_GFXTYPES_H */
