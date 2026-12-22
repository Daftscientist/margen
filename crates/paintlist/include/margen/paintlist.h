/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/paintlist.h: the C functions of the . crate.
 *
 * WebCore's drawing vocabulary: paths, gradients, drawable images, the display list recorder (a graphics
 * context that records), the recorded display list with its text dump, and replay of a list into another
 * context (shim/paintlist_ffi.cpp).
 *
 * No rasteriser is involved: margen_paintlist_install_null_backend() installs the engine's null backend,
 * which answers the few calls that need one. Every function runs on the engine thread. Strings come back as
 * UTF-8 allocated by this crate; free them with margen_paintlist_string_free(). Colours cross as four bytes,
 * red, green, blue, alpha.
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_PAINTLIST_H
#define MARGEN_PAINTLIST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==== Handles =============================================================================================== */

/*
 * Opaque handles to engine objects. The engine C++ that implements these functions gives each handle its
 * engine type before including this header (and defines MARGEN_PAINTLIST_HANDLE_TYPES), so the compiler checks the
 * definitions with the real types.
 */
#ifndef MARGEN_PAINTLIST_HANDLE_TYPES
typedef struct margen_paintlist_path margen_paintlist_path;
typedef struct margen_paintlist_gradient margen_paintlist_gradient;
typedef struct margen_paintlist_image margen_paintlist_image;
typedef struct margen_paintlist_font margen_paintlist_font;
typedef struct margen_paintlist_recorder margen_paintlist_recorder;
typedef struct margen_paintlist_context margen_paintlist_context;
typedef struct margen_paintlist_display_list margen_paintlist_display_list;
#endif

/*
 * A window or an element of a document: what margen_paintlist_record() paints. It is the engine's EventTarget, the
 * object every handle of the web API points at (a margen_element is one), so such a handle is passed as it is. It
 * has a switch of its own, so that the glue of the crates above, which names the handles above, needs no change.
 */
#ifndef MARGEN_PAINTLIST_TARGET_TYPE
typedef struct margen_paintlist_target margen_paintlist_target;
#endif

/* A point, in the coordinate space of the call. */
typedef struct margen_paintlist_point {
    float x;
    float y;
} margen_paintlist_point;

/* A rectangle: its origin and size. */
typedef struct margen_paintlist_rect {
    float x;
    float y;
    float width;
    float height;
} margen_paintlist_rect;

/*
 * Called by margen_paintlist_path_elements() for each element of a path, with the `context` given there. `kind`:
 * 0 move to (1 point), 1 line to (1), 2 quadratic curve to (2), 3 cubic curve to (3), 4 close (0).
 */
typedef void (*margen_paintlist_path_element_visitor)(void* context, uint32_t kind, const margen_paintlist_point* points);

/* ==== Functions ============================================================================================= */

/* Frees a string returned by a margen_paintlist_* function. */
void margen_paintlist_string_free(char* string);

/*
 * Installs the null backend unless a backend is installed already (the registry accepts one backend per process).
 */
void margen_paintlist_install_null_backend(void);

bool margen_paintlist_has_backend(void);

margen_paintlist_path* margen_paintlist_path_new(void);

margen_paintlist_path* margen_paintlist_path_clone(const margen_paintlist_path* path);

void margen_paintlist_path_free(margen_paintlist_path* path);

/*
 * kind: 0 move to, 1 line to, 2 quadratic curve to (control, end), 3 cubic curve to (control 1, control 2, end), 4 close,
 * 5 rectangle (points[0] origin, points[1] size), 6 ellipse in rectangle (same).
 */
void margen_paintlist_path_add(margen_paintlist_path* path, uint32_t kind, const margen_paintlist_point* points);

void margen_paintlist_path_transform(margen_paintlist_path* path, const double matrix[6]);

bool margen_paintlist_path_is_empty(const margen_paintlist_path* path);

margen_paintlist_rect margen_paintlist_path_bounding_rect(const margen_paintlist_path* path);

margen_paintlist_rect margen_paintlist_path_fast_bounding_rect(const margen_paintlist_path* path);

bool margen_paintlist_path_contains(const margen_paintlist_path* path, margen_paintlist_point point, bool even_odd);

/*
 * Visits the path's elements in order: kind 0 move to (1 point), 1 line to (1), 2 quadratic curve to (2), 3 cubic curve
 * to (3), 4 close (0).
 */
void margen_paintlist_path_elements(const margen_paintlist_path* path, margen_paintlist_path_element_visitor visit, void* context);

char* margen_paintlist_path_text(const margen_paintlist_path* path, size_t* length);

/*
 * Gradients. kind: 0 linear (points[0] to points[1]), 1 radial (points[0] radius radii[0] to points[1] radius radii[1]),
 * 2 conic (centre points[0], start angle radii[0] in radians). Colours are interpolated in sRGB, premultiplied, as CSS does
 * by default. spread: 0 pad, 1 reflect, 2 repeat.
 */
margen_paintlist_gradient* margen_paintlist_gradient_new(uint32_t kind, const margen_paintlist_point* points, const float* radii, uint32_t spread);

void margen_paintlist_gradient_add_stop(margen_paintlist_gradient* gradient, float offset, const uint8_t rgba[4]);

size_t margen_paintlist_gradient_stop_count(const margen_paintlist_gradient* gradient);

void margen_paintlist_gradient_free(margen_paintlist_gradient* gradient);

/*
 * `bgra` holds width * height pixels: rows top to bottom with no padding, bytes blue, green, red, alpha, in sRGB. The image starts with one reference, which
 * margen_paintlist_image_free() drops; a display list that draws it holds its own.
 */
margen_paintlist_image* margen_paintlist_image_new(uint32_t width, uint32_t height, const uint8_t* bgra, size_t length, bool premultiplied);

void margen_paintlist_image_free(margen_paintlist_image* image);

void margen_paintlist_image_size(const margen_paintlist_image* image, uint32_t* width, uint32_t* height);

bool margen_paintlist_image_has_alpha(const margen_paintlist_image* image);

/*
 * Fills `rgba` and answers true when the image is a single pixel of one colour.
 */
bool margen_paintlist_image_single_color(const margen_paintlist_image* image, uint8_t rgba[4]);

void margen_paintlist_font_ref(const margen_paintlist_font* font);

void margen_paintlist_font_deref(const margen_paintlist_font* font);

margen_paintlist_recorder* margen_paintlist_recorder_new(float width, float height);

void margen_paintlist_recorder_free(margen_paintlist_recorder* recorder);

void margen_paintlist_save(margen_paintlist_context* context);

/*
 * Answers false, and does nothing, when there is no saved state to go back to.
 */
bool margen_paintlist_restore(margen_paintlist_context* context);

void margen_paintlist_translate(margen_paintlist_context* context, float x, float y);

void margen_paintlist_scale(margen_paintlist_context* context, float x, float y);

void margen_paintlist_rotate(margen_paintlist_context* context, float radians);

void margen_paintlist_set_fill_color(margen_paintlist_context* context, const uint8_t rgba[4]);

void margen_paintlist_set_fill_gradient(margen_paintlist_context* context, margen_paintlist_gradient* gradient);

void margen_paintlist_set_stroke_color(margen_paintlist_context* context, const uint8_t rgba[4]);

void margen_paintlist_set_stroke_thickness(margen_paintlist_context* context, float thickness);

void margen_paintlist_set_alpha(margen_paintlist_context* context, float alpha);

void margen_paintlist_fill_rect(margen_paintlist_context* context, margen_paintlist_rect rect);

void margen_paintlist_fill_rect_with_color(margen_paintlist_context* context, margen_paintlist_rect rect, const uint8_t rgba[4]);

void margen_paintlist_fill_rect_with_gradient(margen_paintlist_context* context, margen_paintlist_rect rect, margen_paintlist_gradient* gradient);

void margen_paintlist_stroke_rect(margen_paintlist_context* context, margen_paintlist_rect rect, float line_width);

void margen_paintlist_clear_rect(margen_paintlist_context* context, margen_paintlist_rect rect);

void margen_paintlist_fill_path(margen_paintlist_context* context, const margen_paintlist_path* path);

void margen_paintlist_stroke_path(margen_paintlist_context* context, const margen_paintlist_path* path);

void margen_paintlist_clip_rect(margen_paintlist_context* context, margen_paintlist_rect rect);

void margen_paintlist_clip_path(margen_paintlist_context* context, const margen_paintlist_path* path, bool even_odd);

void margen_paintlist_draw_image(margen_paintlist_context* context, const margen_paintlist_image* image, margen_paintlist_rect destination, margen_paintlist_rect source);

/*
 * Draws `count` glyphs of `font` with their advances (x, y pairs), the first glyph's origin at `anchor`.
 */
void margen_paintlist_draw_glyphs(margen_paintlist_context* context, const margen_paintlist_font* font, const uint16_t* glyphs, const float* advances, size_t count, margen_paintlist_point anchor);

/*
 * Ends the recording and answers the display list made so far (with one reference); the recorder starts a new list.
 */
const margen_paintlist_display_list* margen_paintlist_recorder_take(margen_paintlist_recorder* recorder);

/*
 * The recorder as the GraphicsContext the drawing calls above take.
 */
margen_paintlist_context* margen_paintlist_recorder_context(margen_paintlist_recorder* recorder);

/*
 * A context that sends every call to both `primary` and `secondary`. It does not own them.
 */
margen_paintlist_context* margen_paintlist_bifurcated_new(margen_paintlist_context* primary, margen_paintlist_context* secondary);

void margen_paintlist_bifurcated_free(margen_paintlist_context* context);

void margen_paintlist_display_list_free(const margen_paintlist_display_list* list);

size_t margen_paintlist_display_list_size(const margen_paintlist_display_list* list);

/*
 * The engine's name for item `index` ("fill-rect", "draw-glyphs" and so on).
 */
char* margen_paintlist_display_list_item_name(const margen_paintlist_display_list* list, size_t index, size_t* length);

/*
 * Item `index` as the engine dumps it, on one line.
 */
char* margen_paintlist_display_list_item_text(const margen_paintlist_display_list* list, size_t index, uint32_t flags, size_t* length);

/*
 * flags: 1 include platform operations, 2 include resource identifiers (addresses; for debugging only).
 */
char* margen_paintlist_display_list_text(const margen_paintlist_display_list* list, uint32_t flags, size_t* length);

/*
 * Draws `list` into `context` as the engine does (GraphicsContext::drawDisplayList): a context that draws applies each item,
 * a recorder records one draw-display-list item that refers to the list.
 */
void margen_paintlist_draw_display_list(const margen_paintlist_display_list* list, margen_paintlist_context* context);

/*
 * Applies each item of `list` to `context` in turn, relative to its current transform: the loop of the engine's
 * GraphicsContext::drawDisplayList, so that a recorder records the items themselves.
 */
void margen_paintlist_replay(const margen_paintlist_display_list* list, margen_paintlist_context* context);

/* ==== Recording a page ====================================================================================== */

/*
 * What margen_paintlist_record() answers.
 */
enum {
    /* The display list was recorded. */
    MARGEN_PAINTLIST_RECORD_OK = 0,
    /* No page painter is installed: the program links the display list but not the painters (paintcompose). */
    MARGEN_PAINTLIST_RECORD_NO_PAGE_PAINTER = 1,
    /*
     * The target is not a window or an element, or it has nothing to paint (no view, or display: none). Also the
     * answer for a null `target` and for a null `list`.
     */
    MARGEN_PAINTLIST_RECORD_NOT_PAINTABLE = 2
};

/*
 * Whether a page painter is installed. This crate holds the display list and cannot walk a page; the painters are a
 * crate above it, which installs itself when it is linked and set up.
 */
bool margen_paintlist_has_page_painter(void);

/*
 * Paints `target`, a window or an element, into a new display list: record(window_or_element) of the public API.
 * A window gives its viewport at the current scroll position. An element gives the element alone, without the page
 * behind it: its box and what its descendants draw inside the rectangle of that box joined with the boxes of its
 * positioned descendants. What is drawn outside that rectangle (a shadow, an outline) is cut off. Style and layout
 * are brought up to date first. On MARGEN_PAINTLIST_RECORD_OK, `*list` holds the list (with one reference; free it
 * with margen_paintlist_display_list_free()) and `*width` and `*height` the size of the picture in CSS pixels.
 * Otherwise nothing is written, and with no page painter installed `target` is not read.
 * No pointer is followed when it is null: a null `target` or `list` answers MARGEN_PAINTLIST_RECORD_NOT_PAINTABLE, and
 * `width` and `height` may be null when the size is not wanted.
 */
int32_t margen_paintlist_record(margen_paintlist_target* target, const margen_paintlist_display_list** list, float* width, float* height);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_PAINTLIST_H */
