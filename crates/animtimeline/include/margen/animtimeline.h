/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * margen/animtimeline.h: the C functions of the . crate.
 *
 * WebKit's animation runtime on a document made by domtree and styled by cssstyle (shim/animtimeline_ffi.cpp):
 * the animation layer, the host's "update animations and send events" step at a time it gives, the
 * animation objects of a document (Web Animations API state and controls), and a recorder of the CSS
 * animation and transition events dispatched to a document.
 *
 * Nodes and documents are domtree's handles (margen/domtree.h). Animations cross as owning handles (one
 * reference each, released with margen_animation_release()). Strings and arrays come back allocated by this
 * crate; free them with the margen_animation_*_free() functions. Times are in milliseconds, as the Web
 * Animations API reports them. Every function runs on the engine thread.
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_ANIMTIMELINE_H
#define MARGEN_ANIMTIMELINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <margen/domtree.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==== Handles =============================================================================================== */

/*
 * Opaque handles to engine objects. The engine C++ that implements these functions gives each handle its
 * engine type before including this header (and defines MARGEN_ANIMTIMELINE_HANDLE_TYPES), so the compiler checks the
 * definitions with the real types.
 */
#ifndef MARGEN_ANIMTIMELINE_HANDLE_TYPES
typedef struct margen_animation margen_animation;
typedef struct margen_animation_recorder margen_animation_recorder;
#endif

/*
 * One recorded event. The strings are UTF-8, freed with margen_animation_string_free(); the target is an owning
 * node handle (release it with margen_dom_release()), or null.
 */
typedef struct margen_animation_event {
    char* event_type;
    size_t event_type_len;
    margen_dom_node* target;
    char* name;
    size_t name_len;
    double elapsed_time;
    char* pseudo_element;
    size_t pseudo_element_len;
} margen_animation_event;

/* ==== Functions ============================================================================================= */

/*
 * Registers the animation layer with the DOM layer registry: documents then have a timeline, elements keep their
 * animations, and style resolved without a render tree runs the animation steps of a style change event. Called once,
 * by the Rust side's ANIMATION_LAYER initializer on the engine thread, after the style layer. The integrated engine
 * registers the same layer (registerEngineDOMLayers()).
 */
void margen_animation_register_layer(void);

/*
 * The host's rendering update step for a document without a window, at `time` milliseconds since the document's time
 * origin: the timelines move to that time, the animations made ready since the last step start, every animation is
 * updated and the pending animation events are dispatched; then the document's style is resolved, which starts and
 * stops CSS animations and transitions for the style changes made since. Returns 0, or 1 when `documentNode` is not a
 * document or the document has a window (its clock drives it).
 */
int margen_animation_update(margen_dom_node* document_node, double time);

/*
 * Whether the document's animations need another update step: some are running or have events to send. 0 or 1.
 */
int margen_animation_needs_update(margen_dom_node* document_node);

/*
 * document.timeline.currentTime: sets *resolved to 1 and returns it, or sets *resolved to 0 before the first update.
 */
double margen_animation_timeline_current_time(margen_dom_node* document_node, int* resolved);

/*
 * The animations of a document (document.getAnimations()) or an element (element.getAnimations()), in composite order,
 * after the document's style is resolved. Stores an array of owning handles in *out (free it with margen_animation_list_free()) and
 * returns its length.
 */
size_t margen_animation_list(margen_dom_node* node, margen_animation*** out);

void margen_animation_release(margen_animation* animation);

/*
 * 0: an animation made by script (Web Animations API), 1: a CSS animation, 2: a CSS transition. *name is the
 * animation's name, the transitioned property, or the animation's id (UTF-8; free it with margen_animation_string_free()).
 */
int margen_animation_kind(margen_animation* handle, char** name, size_t* name_length);

/*
 * The target element of the animation's keyframe effect, as an owning node handle, or null.
 */
margen_dom_node* margen_animation_target(margen_animation* handle);

/*
 * animation.playState: 0 idle, 1 running, 2 paused, 3 finished.
 */
int margen_animation_play_state(margen_animation* handle);

/*
 * animation.pending: 0 or 1.
 */
int margen_animation_pending(margen_animation* handle);

/*
 * animation.currentTime and animation.startTime: *resolved is 0 when the time is unresolved (null).
 */
double margen_animation_current_time(margen_animation* handle, int* resolved);

double margen_animation_start_time(margen_animation* handle, int* resolved);

double margen_animation_playback_rate(margen_animation* handle);

/*
 * animation.play(), animation.pause(), animation.cancel(), animation.finish() and setting animation.currentTime. Return 0, or
 * the WebKit ExceptionCode + 1 of the exception the call throws.
 */
int margen_animation_play(margen_animation* handle);

int margen_animation_pause(margen_animation* handle);

int margen_animation_cancel(margen_animation* handle);

int margen_animation_finish(margen_animation* handle);

int margen_animation_set_current_time(margen_animation* handle, double time);

/*
 * Starts recording the CSS animation and transition events dispatched to a document. Returns the recorder (free it with
 * margen_animation_recorder_free, which stops recording), or null when `documentNode` is not a document.
 */
margen_animation_recorder* margen_animation_recorder_new(margen_dom_node* document_node);

void margen_animation_recorder_free(margen_animation_recorder* handle);

/*
 * The events recorded since the last call: stores an array in *out and returns its length. Free the array with
 * margen_animation_events_free() and each of its strings with margen_animation_string_free().
 */
size_t margen_animation_recorder_take(margen_animation_recorder* handle, margen_animation_event** out);

/*
 * The strings and arrays returned here are allocated here, so they are freed here.
 */
void margen_animation_string_free(char* string);

void margen_animation_list_free(margen_animation** list);

void margen_animation_events_free(margen_animation_event* events);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_ANIMTIMELINE_H */
