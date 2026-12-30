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
 * The library has no network, file or cookie code. A window with MARGEN_ENGINE_LOAD asks a function of yours, the load
 * hook (margen/loader.h), for each style sheet, font and image its page needs; without it nothing named by URL is loaded
 * (inline <style>, style attributes and data: URLs apply). No script runs: <script> elements are kept in the document as
 * inert elements and event handler attributes as plain attributes.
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
struct margen_event_target;
struct margen_media_query_list;
/* What answers a page's requests (margen/loader.h). */
struct margen_load_hook;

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
 *   MARGEN_ENGINE_LOAD     the page's style sheets, @import sheets, fonts and images, each answered by the hook in
 *                          margen_window_init.load_hook, from the loader crate. They are asked for while
 *                          margen_window_loaded or margen_window_poll_loaded runs. Images of styles need
 *                          MARGEN_ENGINE_STYLE too; fonts are asked for when a layout measures text with them, so they
 *                          need MARGEN_ENGINE_LAYOUT.
 * Unknown values are refused with MARGEN_TYPE_ERROR.
 */
typedef int32_t margen_engine;
#define MARGEN_ENGINE_STYLE 1
#define MARGEN_ENGINE_LAYOUT 2
#define MARGEN_ENGINE_ANIMATIONS 3
#define MARGEN_ENGINE_LOAD 4

/* How many limits margen_window_init.load_limits holds, and the value for a limit that is off. */
#define MARGEN_WINDOW_LOAD_LIMIT_COUNT 7
#define MARGEN_WINDOW_LOAD_NO_LIMIT UINT64_MAX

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
    /* For MARGEN_ENGINE_LOAD, which needs load_hook. */
    struct margen_load_hook* load_hook; /* answers each request (margen_load_hook_new); the window takes a reference of
                                           its own, so release yours when you like */
    bool load_cors;                /* check cross-origin fonts and CORS requests as a browser does; default: true */
    bool load_csp;                 /* apply the document's Content-Security-Policy to requests; default: true */
    uint64_t load_limits[MARGEN_WINDOW_LOAD_LIMIT_COUNT]; /* what a page may use, indexed by margen_load_limit
                                      (margen/loader.h). The defaults, in that order: 32 MiB for one response, 256 MiB for
                                      all, 2000 requests, 20 redirects in a row, no limit on requests at once, 30000 ms
                                      for a request, 120000 ms for the page. MARGEN_WINDOW_LOAD_NO_LIMIT turns one off */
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
 * Loads the page: waits until everything it asked for has arrived or failed, then returns. The document's readyState is
 * then "complete" and its load event has fired. The hook is called on this thread, never while the engine is busy, so a
 * hook may use the window; what it answers later, from any thread, ends the wait. A request that fails does not fail the page: its element gets an
 * error event. Call it again after a change that needs something new (an image added by the program). What waits in the
 * window runs too (margen_window_run_tasks). Without MARGEN_ENGINE_LOAD that is all it does. Called from a callback (a
 * listener of an event the program dispatches, for example), it loads the page and leaves the tasks waiting.
 *
 * Fails with MARGEN_INVALID_STATE_ERR when it is called by the hook itself or by a listener of an event it fires, which
 * would wait for themselves, or inside a job of margen_run_on_document_thread, which keeps the engine busy; and with
 * MARGEN_TIMEOUT_ERR for a page that asks for more and more after its time limit.
 */
MARGEN_API margen_status margen_window_loaded(margen_window* self);

/*
 * The same without waiting, for programs with an event loop: calls the hook for what is asked for now, applies what has
 * been answered, and sets *loaded to whether the page has everything. While it is false, call it again after the hook
 * has answered, and at least now and then so that time limits are noticed.
 */
MARGEN_API margen_status margen_window_poll_loaded(margen_window* self, bool* loaded);

/*
 * window as an event target: a new reference. Events that bubble past the document reach it, and the page's load event
 * fires on it (target: the document). Use it with margen_event_target_add_event_listener (margen/dom.h).
 */
MARGEN_API struct margen_event_target* margen_window_event_target(margen_window* self);

/*
 * window.getComputedStyle(element, pseudoElement): the live computed style of an element of this window's document,
 * read with the CSSStyleDeclaration functions of margen/cssom.h. `pseudo_element` is optional (NULL for the element
 * itself, or "::before", "::after", ...). Needs MARGEN_ENGINE_STYLE. On success *result is a new reference.
 */
MARGEN_API margen_status margen_window_get_computed_style(margen_window* self, struct margen_element* element, margen_str pseudo_element,
    struct margen_css_style_declaration** result);

/*
 * window.matchMedia(query): whether the window fits a media query, now and whenever it changes. *result is a new
 * reference; its `matches` is measured against this window, and it gets a `change` event when the answer changes
 * (margen_window_resize_to). A query with a syntax error is no error: as on the web it reads "not all" and matches
 * nothing. The window keeps a list that has a `change` listener, so releasing the handle does not end the listening:
 * remove the listener, or release the window. Needs MARGEN_ENGINE_STYLE (MARGEN_NOT_SUPPORTED_ERR without it).
 */
MARGEN_API margen_status margen_window_match_media(margen_window* self, margen_str query, struct margen_media_query_list** result);

/*
 * window.resizeTo(width, height): gives the window another viewport, in CSS pixels. Styles and geometry are those of the
 * new size when the call returns, and the lists of margen_window_match_media whose answer changed have had their `change`
 * event. There is no `resize` event. Fails with MARGEN_RANGE_ERROR for a width or height of 0, as margen_window_new does.
 */
MARGEN_API margen_status margen_window_resize_to(margen_window* self, uint32_t width, uint32_t height);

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
 * finite number, and MARGEN_INVALID_STATE_ERR when a callback calls it (a listener, a node filter, an observer's callback):
 * a frame runs what waits and dispatches events, which never happens in the middle of another call.
 *
 * What waits in the window runs too (margen_window_run_tasks): before the frame, and again after it for what the frame left
 * waiting.
 */
MARGEN_API margen_status margen_window_advance(margen_window* self, double milliseconds);

/*
 * Runs what waits in the window, as a browser does when a script has ended: the callbacks of mutation observers, the
 * slotchange, toggle and select events, the events of animations without a timeline. The web dispatches these a moment after
 * the call that caused them; here that moment is this call, margen_window_advance, margen_window_loaded and
 * margen_window_poll_loaded, and nothing else: no timer and no thread runs them behind the program's back.
 *
 * First the microtasks run (mutation records are delivered in one, with the slotchange events after them), then each task
 * that waits, in the order they were queued, with the microtasks it left after each one. A task queued meanwhile waits for
 * the next call, so the call always returns. *ran says whether anything ran: to run until nothing waits, call it until it
 * says false.
 *
 * Fails with MARGEN_INVALID_STATE_ERR when a callback calls it (a listener, a node filter, an observer's callback): a task
 * never runs in the middle of another call. It may be called inside a job of margen_run_on_document_thread. What still waits
 * when the window is released is dropped, and nothing waits in its document from then on.
 */
MARGEN_API margen_status margen_window_run_tasks(margen_window* self, bool* ran);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_WINDOW_H */
