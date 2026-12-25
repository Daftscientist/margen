/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * margen/window.h: the Window, the one object you construct to get a document (docs/BINDINGS.md, "The public API").
 *
 * A window holds a document made from the content you give it (an HTML string and its URL), the settings a browser
 * window has (viewport size, device pixel ratio, colour scheme, media type) and the list of engines it runs. From the
 * document on, everything is the standard DOM and CSSOM of margen/dom.h, margen/html.h and margen/cssom.h.
 *
 * Nothing is loaded and nothing runs: style sheets, fonts and images named by URL are not fetched (only inline
 * <style>, style attributes and data: URLs apply), <script> elements are kept in the document as inert elements and
 * event handler attributes as plain attributes.
 *
 * Every function follows margen/abi.h: a window is a reference-counted handle released with margen_window_release,
 * strings are UTF-8 with a length, and a function that can fail returns a margen_status and sets the last error. Any
 * thread may call any function: the engine runs on a thread of its own (the document thread), calls from other threads
 * are handed to it and wait for the result, and callbacks run on the thread whose call caused them (margen/abi.h,
 * "Threads").
 *
 * This header is the one declaration of these functions: the C++ that defines them (shim/window.cpp) includes it, and
 * the crate's Rust declarations are generated from it. Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_WINDOW_H
#define MARGEN_WINDOW_H

#include <margen/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The handles of the web API this header names (margen/dom.h and margen/cssom.h define them). */
struct margen_document;
struct margen_element;
struct margen_css_style_declaration;

typedef struct margen_window margen_window;

/*
 * An engine a window runs, named by the highest stage it adds. Without engines a window has the DOM only. A member
 * that needs an engine the window does not run fails with MARGEN_NOT_SUPPORTED_ERR, naming the engine.
 *   MARGEN_ENGINE_STYLE    computed styles (getComputedStyle), from the cssstyle crate
 *   MARGEN_ENGINE_LAYOUT   geometry (getBoundingClientRect, offsetTop, clientWidth, ...: margen/cssom_view.h), from the
 *                          boxlayout crate; it needs MARGEN_ENGINE_STYLE. The document is laid out when geometry is
 *                          asked for; after a change, only what changed is laid out again. getComputedStyle then gives
 *                          the size a box has (width in pixels). A document with content the engine cannot lay out
 *                          (content-visibility: auto, for example) makes the geometry members fail with
 *                          MARGEN_NOT_SUPPORTED_ERR and a message that names the element.
 *   MARGEN_ENGINE_ANIMATIONS
 *                          CSS animations, CSS transitions and the Web Animations API (element.animate, getAnimations, new
 *                          Animation, ...: margen/web_animations.h), from the animtimeline crate; it needs
 *                          MARGEN_ENGINE_STYLE. They run on the window's clock, which stands still until the program moves it
 *                          with margen_window_advance. Computed styles, and with MARGEN_ENGINE_LAYOUT the geometry, are those
 *                          of the clock's time.
 * Unknown values are refused with MARGEN_TYPE_ERROR.
 */
typedef int32_t margen_engine;
#define MARGEN_ENGINE_STYLE 1
#define MARGEN_ENGINE_LAYOUT 2
#define MARGEN_ENGINE_ANIMATIONS 3

/*
 * What a window is made from. Initialise it with margen_window_init_default, then set what you need; a null string
 * means "the default".
 */
typedef struct margen_window_init {
    size_t struct_size;            /* sizeof(margen_window_init), set by margen_window_init_default */
    margen_str html;               /* the content, parsed as a browser parses a page ("" gives <html>, <head> and
                                      <body>); null, the default, leaves the document empty, to be built with the DOM */
    margen_str content_type;       /* "text/html" (the default), "application/xhtml+xml" or "application/xml" */
    margen_str base_url;           /* the document's URL, which relative URLs resolve against; default: about:blank */
    uint32_t width;                /* the viewport in CSS pixels; default: 1280 */
    uint32_t height;               /* default: 720 */
    double device_pixel_ratio;     /* default: 1 */
    margen_str media_type;         /* "screen" (the default) or "print" */
    margen_str color_scheme;       /* the host's preference: "light" (the default) or "dark" */
    const margen_engine* engines;  /* the engines to run, in any order; default: none */
    size_t engine_count;
} margen_window_init;

/* Sets struct_size and every member to its default. */
MARGEN_API void margen_window_init_default(margen_window_init* out);

/*
 * Makes a window: parses `init->html` into its document as a browser would, with the settings in `init`, and checks
 * the engine list (a missing engine that another needs is an error that says what to add). `init` may be NULL for
 * every default. On success *result is a new reference. The first call starts the engine thread (margen_init); a
 * window made on any thread can be used from any thread.
 */
MARGEN_API margen_status margen_window_new(const margen_window_init* init, margen_window** result);

MARGEN_API margen_window* margen_window_retain(margen_window* self);
MARGEN_API void margen_window_release(margen_window* self);
/* Releases self on the document thread, from any thread: queued until margen_drain_release_queue(). */
MARGEN_API void margen_window_release_later(margen_window* self);

/* window.document: a new reference to the window's document. */
MARGEN_API struct margen_document* margen_window_document(margen_window* self);

/* window.innerWidth and window.innerHeight: the viewport in CSS pixels. */
MARGEN_API uint32_t margen_window_inner_width(margen_window* self);
MARGEN_API uint32_t margen_window_inner_height(margen_window* self);

/* window.devicePixelRatio. */
MARGEN_API double margen_window_device_pixel_ratio(margen_window* self);

/* Whether the window runs `engine`. */
MARGEN_API bool margen_window_has_engine(margen_window* self, margen_engine engine);

/*
 * window.getComputedStyle(element, pseudoElement): the live computed style of an element of this window's document,
 * read with the CSSStyleDeclaration functions of margen/cssom.h. `pseudo_element` is optional (NULL for the element
 * itself, or "::before", "::after", ...). Needs MARGEN_ENGINE_STYLE. On success *result is a new reference.
 */
MARGEN_API margen_status margen_window_get_computed_style(margen_window* self, struct margen_element* element, margen_str pseudo_element,
    struct margen_css_style_declaration** result);

/*
 * Moves the window's clock `milliseconds` forward and runs the animations to that time: the document's timeline
 * (document.timeline.currentTime) gets the new time, every animation and transition is updated, and their events are
 * dispatched. A new window's clock is at 0, where the animations of its style sheets start. What the program did since the
 * last call (a class that starts a transition, element.animate()) happened at the time before this call, so it has run for
 * `milliseconds` when the call returns.
 *
 * One call is one frame, however long: an animation shorter than the step finishes in it, and one that repeats several times
 * in it sends one animationiteration event, as in a browser that drops frames. Call it with 1000.0 / 60 again and again to
 * see every frame of a 60 Hz screen; with 0 it applies what the program did without moving the time.
 *
 * Nothing else moves the clock: there is no timer, no thread and no wall clock, so the same calls give the same values.
 * Needs MARGEN_ENGINE_ANIMATIONS. Fails with MARGEN_RANGE_ERROR for a time below 0, MARGEN_TYPE_ERROR for one that is not a
 * finite number, and MARGEN_INVALID_STATE_ERR when a listener of an event this function dispatches calls it.
 */
MARGEN_API margen_status margen_window_advance(margen_window* self, double milliseconds);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_WINDOW_H */
