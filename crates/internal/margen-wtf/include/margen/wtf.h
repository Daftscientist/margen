/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * margen/wtf.h: the C functions of margen-wtf.
 *
 * - The engine thread's start (src/engine.rs runs it on the thread it creates; shim/engine_thread.cpp).
 * - The host-driven run loop (src/host_loop.rs wraps it as HostLoop, Dispatcher, Timer and Observer;
 *   src/host_loop.cpp). Another language can bind these directly.
 * - Test support: the WebCore globals this crate carries next to WTF (the main thread, WebCore timers, the
 *   per-thread data, PAL's text encodings, the common atom strings), which the crate's tests drive
 *   (shim/webcore_base_ffi.cpp).
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_WTF_H
#define MARGEN_WTF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==== The engine thread ==================================================================================== */

/*
 * Makes the calling thread WebKit's main thread and builds the common atom strings in its atom table, as the
 * engine does first at startup. Called once, by the engine thread, before its first job. Returns false, and
 * does nothing else, when another thread is already WebKit's main thread.
 */
bool margen_engine_thread_start(void);

/* ==== The host-driven run loop ============================================================================= */

/*
 * All of these act on WTF's main run loop, the one WebCore's timers and callOnMainThread() use. The thread
 * that calls margen_host_loop_attach() first becomes WTF's main thread. Unless a function says otherwise, it
 * must be called on that thread.
 *
 * Times are seconds on WTF's monotonic clock (margen_monotonic_now()), or on the clock the host installed with
 * margen_host_loop_set_clock().
 *
 * Callbacks come with a `context` pointer, which is the caller's and is passed back unchanged, and, where they
 * may outlive the call, a `drop` function that releases the context once the run loop no longer needs it.
 */

/* A function called with the caller's context. */
typedef void (*margen_host_callback)(void* context);

/* A clock: the current time in seconds, read with the caller's context. */
typedef double (*margen_host_clock)(void* context);

/* A timer on the main run loop (margen_host_timer_create). */
typedef struct margen_host_timer margen_host_timer;

/* An observer of the main run loop's activity (margen_host_observer_create). */
typedef struct margen_host_observer margen_host_observer;

/* The current time on WTF's monotonic clock, in seconds. Any thread. */
double margen_monotonic_now(void);

/*
 * Initializes WTF on the calling thread and makes it WTF's main thread, unless another thread already is.
 * Returns whether the calling thread is WTF's main thread.
 */
bool margen_host_loop_attach(void);

/*
 * Runs the main run loop's pending work: every timer due at `now`, then the functions dispatched before the
 * call. Never blocks. Returns false when nothing is scheduled; otherwise returns true and stores in
 * *next_deadline when to call again (`now` when work is already waiting).
 */
bool margen_run_pending_work(double now, double* next_deadline);

/*
 * Sets the function the main run loop calls, from any thread, when it has new work for the host: a function
 * was dispatched, or a timer now fires before every other one. `wake` must be thread-safe and must only tell
 * the host's thread to call margen_run_pending_work(). A null `wake` removes it. `drop` releases `context`
 * when the function is replaced, from whichever thread last used it.
 */
void margen_host_loop_set_waker(margen_host_callback wake, margen_host_callback drop, void* context);

/*
 * Sets the clock that timers on the main run loop are scheduled against. `now` may be called from any thread
 * that starts a timer. A null `now` restores WTF's monotonic clock. Install it before starting timers:
 * deadlines already scheduled are not recomputed.
 */
void margen_host_loop_set_clock(margen_host_clock now, margen_host_callback drop, void* context);

/* The current time on the main run loop's clock, in seconds. Any thread. */
double margen_host_loop_now(void);

/*
 * Queues `call(context)` to run on the main thread during a later margen_run_pending_work() call, after the
 * functions queued before it. Any thread, once the loop is attached. `call` takes ownership of `context`; if
 * the function never runs, `drop(context)` is called instead.
 */
void margen_host_loop_dispatch(margen_host_callback call, margen_host_callback drop, void* context);

/*
 * A timer on the main run loop calling `fired(context)` each time it fires; `drop(context)` runs when it is
 * destroyed. Main thread only, like every margen_host_timer_* function.
 */
margen_host_timer* margen_host_timer_create(margen_host_callback fired, margen_host_callback drop, void* context);

/* Starts (or restarts) the timer to fire `seconds` from now on the loop's clock, once or every `seconds`. */
void margen_host_timer_start(margen_host_timer* timer, double seconds, bool repeating);

void margen_host_timer_stop(margen_host_timer* timer);

bool margen_host_timer_is_active(margen_host_timer* timer);

/* Lower values fire first among the timers due in one margen_run_pending_work() call (default 0). */
void margen_host_timer_set_priority(margen_host_timer* timer, int priority);

/*
 * Stops the timer and releases it. If called from the timer's own callback, the timer is freed when the
 * callback returns.
 */
void margen_host_timer_destroy(margen_host_timer* timer);

/*
 * An observer of the main run loop's activity: calls `fired(context)` on the main thread each time the loop
 * does any of `activities`, a bit set (before waiting 1, entry 2, exit 4, after waiting 8). During
 * margen_run_pending_work() entry and after-waiting come before the pass's work, before-waiting and exit after
 * it, and an observer watching several of them is called once per time. Observers with a lower `order` are
 * called first. A one-shot observer stops after its first call. Main thread only; `drop(context)` runs when
 * the observer is destroyed or has stopped itself.
 */
margen_host_observer* margen_host_observer_create(uint8_t activities, uint8_t order, bool repeating, margen_host_callback fired,
    margen_host_callback drop, void* context);

/* Stops the observer and releases it; no further calls, and its context is dropped. Safe from the observer's own callback. */
void margen_host_observer_destroy(margen_host_observer* observer);

/* ==== Test support: the WebCore globals ==================================================================== */

/* An owned byte buffer: `data` is null when `length` is 0. Free it with margen_wtf_bytes_free(). */
typedef struct margen_wtf_bytes {
    uint8_t* data;
    size_t length;
} margen_wtf_bytes;

/* Frees a buffer returned by a margen_wtf_* function. Freeing an empty buffer does nothing. */
void margen_wtf_bytes_free(margen_wtf_bytes bytes);

/* A WebCore timer on the thread that created it (margen_wtf_timer_create). */
typedef struct margen_wtf_timer margen_wtf_timer;

/*
 * Make the calling thread WTF's main thread and give it the main run loop. Timers and atom strings belong to
 * the thread that creates them; WebCore's shared timer only runs on the main thread. Only the first call has
 * an effect.
 */
void margen_wtf_initialize_main_thread(void);

bool margen_wtf_is_main_thread(void);

/*
 * Run the current thread's pending run loop work once, as a host does (against the loop's clock): due timers
 * fire, dispatched functions run. Never blocks.
 */
void margen_wtf_run_pending_work(void);

/*
 * A one-shot or repeating WebCore timer on the current thread. `fired` is called with `context` on that
 * thread, from margen_wtf_run_pending_work(), each time the timer fires.
 */
margen_wtf_timer* margen_wtf_timer_create(margen_host_callback fired, void* context);

void margen_wtf_timer_start_one_shot(margen_wtf_timer* timer, double seconds);

void margen_wtf_timer_stop(margen_wtf_timer* timer);

bool margen_wtf_timer_is_active(const margen_wtf_timer* timer);

void margen_wtf_timer_destroy(margen_wtf_timer* timer);

/*
 * The address of the current thread's WebCore::ThreadGlobalData, created on first use. `pal` gets the address
 * of the same object as seen through PAL (its base class), so a caller can check that both layers share one
 * instance. Addresses only: they are compared, never dereferenced.
 */
uintptr_t margen_wtf_thread_global_data(uintptr_t* pal);

/*
 * The canonical name of a text encoding label ("latin1" is "windows-1252"), or an empty buffer when the label
 * names no encoding WebKit knows.
 */
margen_wtf_bytes margen_wtf_text_encoding_name(const char* label, size_t length);

/*
 * Encode UTF-8 text into the encoding a label names. Unencodable characters become XML character references
 * ("&#1758;"). Returns false when the label names no encoding.
 */
bool margen_wtf_text_encode(const char* label, size_t label_length, const char* utf8, size_t length, margen_wtf_bytes* out);

/*
 * Decode bytes in the encoding a label names into UTF-8. Malformed input decodes to U+FFFD and sets
 * *saw_error. Returns false when the label names no encoding.
 */
bool margen_wtf_text_decode(const char* label, size_t label_length, const uint8_t* bytes, size_t length, margen_wtf_bytes* out,
    bool* saw_error);

/* WebCore's common atom strings ("*", "none", "text/html", ...), created on the main thread. */
void margen_wtf_initialize_common_atom_strings(void);

/*
 * The value of a common atom string by its name in CommonAtomStrings.h ("star", "textHTMLContentType"), and
 * whether it is the atom the current thread's atom table holds for that text. Empty when the name is unknown.
 */
margen_wtf_bytes margen_wtf_common_atom(const char* name, bool* is_table_atom);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_WTF_H */
