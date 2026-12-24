/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * margen/window_loading.h: what the two halves of a window's Load engine ask of each other. It is not part of the public
 * API: programs use margen_window_loaded and margen_window_poll_loaded (margen/window.h).
 *
 * The Rust half (src/loading.rs) keeps the requests the page has made and gives them to the program's hook, on the
 * program's thread. The C++ half (shim/window_loading.cpp) runs on the engine thread: it applies the answers to the
 * document and finds out what the page needs next.
 */
#ifndef MARGEN_WINDOW_LOADING_H
#define MARGEN_WINDOW_LOADING_H

#include <margen/window.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The Rust half's state for one window. */
typedef struct margen_window_loading margen_window_loading;

struct margen_loader; /* margen/loader.h */

/* What the Rust half offers. */
typedef struct margen_window_loading_functions {
    /* The loading of a new window, whose hook is borrowed; *loader is given to the document's requester, which owns it. */
    margen_window_loading* (*create)(struct margen_load_hook* hook, const uint64_t* limits, struct margen_loader** loader);
    /* The window is going: nothing more is given to the hook. */
    void (*close)(margen_window_loading* loading);
    /* Releases what create returned; it may release the hook, so it runs on the thread that released the window. */
    void (*release)(margen_window_loading* loading);
    /* margen_window_loaded and margen_window_poll_loaded. */
    margen_status (*wait)(margen_window* window);
    margen_status (*poll)(margen_window* window, bool* loaded);
} margen_window_loading_functions;

/* Registers the Rust half (margen_init does it). The table is copied. */
void margen_window_register_loading(const margen_window_loading_functions* functions);

/* The loading of a window, borrowed; NULL for a window without MARGEN_ENGINE_LOAD. Any thread may ask. */
margen_window_loading* margen_window_get_loading(margen_window* self);

/* Where a page is after margen_window_load_step. */
typedef int32_t margen_window_load_progress;
#define MARGEN_WINDOW_LOAD_DONE 0    /* it has everything it asked for */
#define MARGEN_WINDOW_LOAD_WORKING 1 /* there is more to do at once */
#define MARGEN_WINDOW_LOAD_WAITING 2 /* nothing happens until the hook answers */

/*
 * Goes on loading the page, on the engine thread: applies the answers that have arrived, asks for what the styles and
 * the layout need now, and fires the load and error events that are due, the page's own load event last.
 */
margen_status margen_window_load_step(margen_window* self, margen_window_load_progress* progress);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_WINDOW_LOADING_H */
