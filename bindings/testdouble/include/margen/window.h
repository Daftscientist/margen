/*
 * TEST DOUBLE. Not shipped.
 *
 * A hand-written subset of the real library's margen/window.h (crates/margen/include/margen/window.h), with the same
 * declarations and struct layout: the Window the language packages make their documents with. The test double's window
 * holds an empty document and the settings it was given; it parses nothing and computes no style.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#ifndef MARGEN_WINDOW_H
#define MARGEN_WINDOW_H

#include "dom.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct margen_window margen_window;
struct margen_load_hook;

typedef int32_t margen_engine;
#define MARGEN_ENGINE_STYLE 1
#define MARGEN_ENGINE_LAYOUT 2
#define MARGEN_ENGINE_ANIMATIONS 3
#define MARGEN_ENGINE_LOAD 4
#define MARGEN_WINDOW_LOAD_LIMIT_COUNT 7
#define MARGEN_WINDOW_LOAD_NO_LIMIT UINT64_MAX

typedef struct margen_window_init {
    size_t struct_size;
    margen_str html;
    margen_str content_type;
    margen_str base_url;
    uint32_t width;
    uint32_t height;
    double device_pixel_ratio;
    margen_str media_type;
    margen_str color_scheme;
    const margen_engine* engines;
    size_t engine_count;
    struct margen_load_hook* load_hook;
    bool load_cors;
    bool load_csp;
    uint64_t load_limits[MARGEN_WINDOW_LOAD_LIMIT_COUNT];
} margen_window_init;

MARGEN_API void margen_window_init_default(margen_window_init* out);
/* Refuses content and the engines but Style: the test double has no parser, layout engine, animations or loader. */
MARGEN_API margen_status margen_window_new(const margen_window_init* init, margen_window** result);
MARGEN_API margen_window* margen_window_retain(margen_window* self);
MARGEN_API void margen_window_release(margen_window* self);
MARGEN_API void margen_window_release_later(margen_window* self);
MARGEN_API margen_document* margen_window_document(margen_window* self);
MARGEN_API uint32_t margen_window_inner_width(margen_window* self);
MARGEN_API uint32_t margen_window_inner_height(margen_window* self);
MARGEN_API double margen_window_device_pixel_ratio(margen_window* self);
MARGEN_API bool margen_window_has_engine(margen_window* self, margen_engine engine);
/* Nothing is loaded, so a page is always loaded. */
MARGEN_API margen_status margen_window_loaded(margen_window* self);
MARGEN_API margen_status margen_window_poll_loaded(margen_window* self, bool* loaded);
MARGEN_API margen_event_target* margen_window_event_target(margen_window* self);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_WINDOW_H */
