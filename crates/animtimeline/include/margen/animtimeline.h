/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/animtimeline.h: the C functions of the animtimeline crate.
 *
 * WebKit's animation runtime on a document made by domtree and styled by cssstyle (shim/animtimeline_ffi.cpp):
 * the animation layer, the host's "update animations and send events" step at a time it gives, the
 * animation objects of a document (Web Animations API state and controls), and a recorder of the CSS
 * animation and transition events dispatched to a document.
 *
 * Nodes and documents are domtree's handles (margen/domtree.h). Animations cross as owning handles (one
 * reference each, released with margen_animtimeline_release()). Strings and arrays come back allocated by this
 * crate; free them with the margen_animtimeline_*_free() functions. Times are in milliseconds, as the Web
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
typedef struct margen_animtimeline_animation margen_animtimeline_animation;
typedef struct margen_animtimeline_recorder margen_animtimeline_recorder;
typedef struct margen_animtimeline_timeline margen_animtimeline_timeline;
#endif

/*
 * A time of a timeline or an animation. A document timeline and its animations count milliseconds; a scroll or view timeline and
 * its animations count percent. An unresolved time is the web's null.
 */
typedef enum margen_animtimeline_time_unit {
    MARGEN_ANIMTIMELINE_TIME_UNRESOLVED = 0,
    MARGEN_ANIMTIMELINE_TIME_MILLISECONDS = 1,
    MARGEN_ANIMTIMELINE_TIME_PERCENT = 2
} margen_animtimeline_time_unit;

typedef struct margen_animtimeline_time {
    int unit;
    double value;
} margen_animtimeline_time;

/*
 * The geometry of a scroll container that the host scrolls, in CSS pixels, with the meaning of the CSSOM View members of the same
 * names: the scroll position, the visible size without borders, and the size of the content.
 */
typedef struct margen_animtimeline_scroll_container {
    double scroll_left;
    double scroll_top;
    double client_width;
    double client_height;
    double scroll_width;
    double scroll_height;
} margen_animtimeline_scroll_container;

/*
 * The border box of an element that the host lays out, in CSS pixels. x and y count from the padding box of the element's scroll
 * container, as if nothing were scrolled or transformed.
 */
typedef struct margen_animtimeline_box {
    double x;
    double y;
    double width;
    double height;
} margen_animtimeline_box;

/*
 * One recorded event. The strings are UTF-8, freed with margen_animtimeline_string_free(); the target is an owning
 * node handle (release it with margen_dom_release()), or null.
 */
typedef struct margen_animtimeline_event {
    char* event_type;
    size_t event_type_len;
    margen_dom_node* target;
    char* name;
    size_t name_len;
    double elapsed_time;
    char* pseudo_element;
    size_t pseudo_element_len;
} margen_animtimeline_event;

/*
 * A property of a keyframe: a CSS property name (or a custom property, or the web's attribute name such as
 * marginLeft) and its value as CSS text. UTF-8, not terminated. As an argument the strings are borrowed for
 * the call; in a margen_animtimeline_computed_keyframe they are owned (free each with margen_animtimeline_string_free()).
 */
typedef struct margen_animtimeline_keyframe_property {
    const char* name;
    size_t name_len;
    const char* value;
    size_t value_len;
} margen_animtimeline_keyframe_property;

/*
 * A keyframe given by the host. has_offset is 0 for a keyframe without an offset. With a `range` (length 0: none), the
 * name of a range of a scroll-driven timeline ("entry"), the offset is a part of that range. easing is CSS text (length 0:
 * linear). composite: 0 auto, 1 replace, 2 add, 3 accumulate; another value is a TypeError.
 */
typedef struct margen_animtimeline_keyframe {
    int has_offset;
    double offset;
    const char* range;
    size_t range_len;
    const char* easing;
    size_t easing_len;
    int composite;
    const margen_animtimeline_keyframe_property* properties;
    size_t property_count;
} margen_animtimeline_keyframe;

/*
 * The timing members to set (OptionalEffectTiming). `present` has one bit for each member that is given: 1 delay,
 * 2 end_delay, 4 fill, 8 iteration_start, 16 iterations, 32 duration (a number of milliseconds), 64 duration
 * "auto", 128 direction, 256 easing. Delay, end_delay and duration are in milliseconds. fill: 0 auto, 1 none,
 * 2 forwards, 3 backwards, 4 both. direction: 0 normal, 1 reverse, 2 alternate, 3 alternate-reverse.
 *
 * As the web's bindings do, the functions that take a timing refuse (with a TypeError) a delay, end_delay or
 * iteration_start that is NaN or infinite, and a fill or direction that is not one of the values above, when that
 * member is present. iterations and duration may be infinite.
 */
typedef struct margen_animtimeline_timing {
    uint32_t present;
    double delay;
    double end_delay;
    double iteration_start;
    double iterations;
    double duration;
    int fill;
    int direction;
    const char* easing;
    size_t easing_len;
} margen_animtimeline_timing;

/*
 * The arguments of Element.animate() and of the constructors: keyframes, timing, the effect's composite (0
 * replace, 1 add, 2 accumulate), the animation's id and, for a pseudo-element target, its selector text (length
 * 0: the element itself). play is 1 for animate() (the animation plays at once) and 0 for the constructors (the
 * animation is idle until played). With has_timeline 0 the animation is on the document's timeline; with 1 it is on
 * `timeline`, which may be null for none. range_start and range_end are CSS text, or null for "normal".
 */
typedef struct margen_animtimeline_animate_request {
    const margen_animtimeline_keyframe* keyframes;
    size_t keyframe_count;
    margen_animtimeline_timing timing;
    int composite;
    const char* id;
    size_t id_len;
    const char* pseudo_element;
    size_t pseudo_element_len;
    int play;
    int has_timeline;
    margen_animtimeline_timeline* timeline;
    const char* range_start;
    size_t range_start_len;
    const char* range_end;
    size_t range_end_len;
} margen_animtimeline_animate_request;

/*
 * An effect's timing, specified (AnimationEffect.getTiming()) or computed (getComputedTiming()). duration_auto
 * is 1 when the specified duration is "auto" (the computed one is always a number). Times are in milliseconds, or in
 * percent of the timeline: the duration when duration_percent is 1, and start_time, end_time, active_duration and
 * local_time when in_percent is 1 (the computed timing of an effect on a scroll or view timeline). An unresolved value
 * has its *_resolved flag 0. start_time, end_time, active_duration, local_time, progress and current_iteration are
 * filled for the computed timing only (0 for the specified one). easing is owned: free it with
 * margen_animtimeline_string_free().
 */
typedef struct margen_animtimeline_timing_values {
    double delay;
    double end_delay;
    int fill;
    double iteration_start;
    double iterations;
    int duration_auto;
    int duration_percent;
    double duration;
    int direction;
    char* easing;
    size_t easing_len;
    int in_percent;
    double start_time;
    double end_time;
    double active_duration;
    int local_time_resolved;
    double local_time;
    int progress_resolved;
    double progress;
    int current_iteration_resolved;
    double current_iteration;
} margen_animtimeline_timing_values;

/*
 * A keyframe as getKeyframes() returns it. easing and the properties' strings are owned (free each string with
 * margen_animtimeline_string_free()); the properties array and the array of keyframes are freed by
 * margen_animtimeline_keyframes_free().
 */
typedef struct margen_animtimeline_computed_keyframe {
    int has_offset;
    double offset;
    char* range;
    size_t range_len;
    double computed_offset;
    char* easing;
    size_t easing_len;
    int composite;
    margen_animtimeline_keyframe_property* properties;
    size_t property_count;
} margen_animtimeline_computed_keyframe;

/* ==== Functions ============================================================================================= */

/*
 * Registers the animation layer with the DOM layer registry: documents then have a timeline, elements keep their
 * animations, and style that is resolved when it is read runs the animation steps of a style change event. Called once,
 * by the Rust side's ANIMATION_LAYER initializer on the engine thread, after the style layer. The integrated engine
 * registers the same layer (registerEngineDOMLayers()).
 */
void margen_animtimeline_register_layer(void);

/*
 * The host's rendering update step for a document without a window, at `time` milliseconds since the document's time
 * origin: the timelines move to that time, the animations made ready since the last step start, every animation is
 * updated and the pending animation events are dispatched; then the document's style is resolved, which starts and
 * stops CSS animations and transitions for the style changes made since. Returns 0, or 1 when `documentNode` is not a
 * document or the document has a window (its clock drives it).
 */
int margen_animtimeline_update(margen_dom_node* document_node, double time);

/*
 * Whether style computed for the document runs its CSS animations and transitions (1, the default) or leaves them as
 * computed values (0). For a window that does not run animations; set it before the first style is computed.
 */
void margen_animtimeline_set_runs_animations(margen_dom_node* document_node, int runs);

/*
 * Whether a layout of the document is kept between its uses (1) or not (0, the default): margen_dom_set_document_layout()
 * with MARGEN_DOM_LAYOUT_KEPT. An animated value is then a change of the document's styles, so that the next question
 * about its geometry lays it out again.
 */
void margen_animtimeline_set_keeps_layout(margen_dom_node* document_node, int keeps);

/*
 * How many style rules and inline styles were searched for the name of a transition, an animation or a timeline since the
 * document was made: the first read of a style searches all of them, and after that only new and changed ones are. For tests that
 * count the work of reading a style.
 */
uint64_t margen_animtimeline_searched_styles(margen_dom_node* document_node);

/*
 * Whether the document's animations need another update step: some are running or have events to send. 0 or 1.
 */
int margen_animtimeline_needs_update(margen_dom_node* document_node);

/*
 * When the document's animations need the next update: returns 1 and sets *delay to the milliseconds after the last update (0 for
 * the next frame), or returns 0 when only a change of the document or of its geometry can make one necessary.
 */
int margen_animtimeline_next_update(margen_dom_node* document_node, double* delay);

/*
 * document.timeline.currentTime: sets *resolved to 1 and returns it, or sets *resolved to 0 before the first update.
 */
double margen_animtimeline_timeline_current_time(margen_dom_node* document_node, int* resolved);

/*
 * The animations of a document (document.getAnimations()) or an element (element.getAnimations()), in composite order,
 * after the document's style is resolved. Stores an array of owning handles in *out (free it with margen_animtimeline_list_free()) and
 * returns its length.
 */
size_t margen_animtimeline_list(margen_dom_node* node, margen_animtimeline_animation*** out);

void margen_animtimeline_release(margen_animtimeline_animation* animation);

/*
 * 0: an animation made by script (Web Animations API), 1: a CSS animation, 2: a CSS transition. *name is the
 * animation's name, the transitioned property, or the animation's id (UTF-8; free it with margen_animtimeline_string_free()).
 */
int margen_animtimeline_kind(margen_animtimeline_animation* handle, char** name, size_t* name_length);

/*
 * The target element of the animation's keyframe effect, as an owning node handle, or null.
 */
margen_dom_node* margen_animtimeline_target(margen_animtimeline_animation* handle);

/*
 * animation.playState: 0 idle, 1 running, 2 paused, 3 finished.
 */
int margen_animtimeline_play_state(margen_animtimeline_animation* handle);

/*
 * animation.pending: 0 or 1.
 */
int margen_animtimeline_pending(margen_animtimeline_animation* handle);

/*
 * animation.currentTime and animation.startTime: *resolved is 0 when the time is unresolved (null).
 */
double margen_animtimeline_current_time(margen_animtimeline_animation* handle, int* resolved);

double margen_animtimeline_start_time(margen_animtimeline_animation* handle, int* resolved);

double margen_animtimeline_playback_rate(margen_animtimeline_animation* handle);

/*
 * animation.play(), animation.pause(), animation.cancel(), animation.finish() and setting animation.currentTime. Return 0, or
 * the WebKit ExceptionCode + 1 of the exception the call throws.
 */
int margen_animtimeline_play(margen_animtimeline_animation* handle);

int margen_animtimeline_pause(margen_animtimeline_animation* handle);

int margen_animtimeline_cancel(margen_animtimeline_animation* handle);

int margen_animtimeline_finish(margen_animtimeline_animation* handle);

int margen_animtimeline_set_current_time(margen_animtimeline_animation* handle, double time);

/*
 * Starts recording the CSS animation and transition events dispatched to a document. Returns the recorder (free it with
 * margen_animtimeline_recorder_free, which stops recording), or null when `documentNode` is not a document.
 */
margen_animtimeline_recorder* margen_animtimeline_recorder_new(margen_dom_node* document_node);

void margen_animtimeline_recorder_free(margen_animtimeline_recorder* handle);

/*
 * The events recorded since the last call: stores an array in *out and returns its length. Free the array with
 * margen_animtimeline_events_free() and each of its strings with margen_animtimeline_string_free().
 */
size_t margen_animtimeline_recorder_take(margen_animtimeline_recorder* handle, margen_animtimeline_event** out);

/* ---- Animations made by the host (Element.animate(), new KeyframeEffect(), new Animation()) ---- */

/*
 * A keyframe effect for `element` with the request's keyframes, timing and composite operation, and an animation
 * of it on the document's timeline (playing when request->play is 1). Stores the animation as an owning handle in
 * *out. Returns 0, or the WebKit ExceptionCode + 1 of the exception the web call would throw: a TypeError for bad
 * keyframes or timing, a SyntaxError for a pseudo-element selector that does not parse.
 */
int margen_animtimeline_animate(margen_dom_node* element, const margen_animtimeline_animate_request* request, margen_animtimeline_animation** out);

/*
 * The web's name of a WebKit exception code (as returned above, minus 1): "TypeError", "InvalidStateError"...
 * A static string.
 */
const char* margen_animtimeline_exception_name(int code);

/*
 * animation.id and its setter. The id is owned (free it with margen_animtimeline_string_free()).
 */
void margen_animtimeline_id(margen_animtimeline_animation* handle, char** id, size_t* length);

void margen_animtimeline_set_id(margen_animtimeline_animation* handle, const char* id, size_t length);

/*
 * effect.getTiming() (computed 0) or effect.getComputedTiming() (computed 1). Returns 1 for an animation without
 * an effect, else 0.
 */
int margen_animtimeline_effect_timing(margen_animtimeline_animation* handle, int computed, margen_animtimeline_timing_values* out);

/*
 * effect.updateTiming(timing). Returns 0 or the exception code + 1.
 */
int margen_animtimeline_update_timing(margen_animtimeline_animation* handle, const margen_animtimeline_timing* timing);

/*
 * effect.getKeyframes(): stores an array in *out and returns its length (free it with
 * margen_animtimeline_keyframes_free()). The properties of a keyframe are in no particular order.
 */
size_t margen_animtimeline_keyframes(margen_animtimeline_animation* handle, margen_animtimeline_computed_keyframe** out);

/*
 * effect.setKeyframes(keyframes). Returns 0 or the exception code + 1.
 */
int margen_animtimeline_set_keyframes(margen_animtimeline_animation* handle, const margen_animtimeline_keyframe* keyframes, size_t count);

/*
 * animation.playbackRate = rate, animation.updatePlaybackRate(rate) and animation.reverse(). Return 0 or the exception
 * code + 1: a TypeError for a rate that is NaN or infinite.
 */
int margen_animtimeline_set_playback_rate(margen_animtimeline_animation* handle, double rate);

int margen_animtimeline_update_playback_rate(margen_animtimeline_animation* handle, double rate);

int margen_animtimeline_reverse(margen_animtimeline_animation* handle);

/*
 * animation.startTime = time; `resolved` 0 sets it to null. Returns 0 or the exception code + 1.
 */
int margen_animtimeline_set_start_time(margen_animtimeline_animation* handle, double time, int resolved);

/*
 * animation.replaceState: 0 active, 1 removed, 2 persisted. animation.persist(). animation.commitStyles() (0 or
 * the exception code + 1).
 */
int margen_animtimeline_replace_state(margen_animtimeline_animation* handle);

void margen_animtimeline_persist(margen_animtimeline_animation* handle);

int margen_animtimeline_commit_styles(margen_animtimeline_animation* handle);

/* ---- Timelines, and what an animation has of them ---- */

/*
 * document.timeline (origin_time null) or new DocumentTimeline({ originTime }), in milliseconds. This and the two functions below
 * store an owning handle in *out (release it with margen_animtimeline_timeline_release()) and return 0, or the exception code + 1.
 */
int margen_animtimeline_document_timeline(margen_dom_node* document_node, const double* origin_time, margen_animtimeline_timeline** out);

/*
 * new ScrollTimeline({ source, axis }). `source` is an element, or a document for its scrolling element. axis: 0 block, 1 inline,
 * 2 x, 3 y.
 */
int margen_animtimeline_scroll_timeline(margen_dom_node* source, int axis, margen_animtimeline_timeline** out);

/*
 * new ViewTimeline({ subject, axis, inset }). `inset` is the CSS text of a view-timeline-inset: "auto", "10px 20%"; a TypeError for
 * other text.
 */
int margen_animtimeline_view_timeline(margen_dom_node* subject, int axis, const char* inset, size_t inset_length, margen_animtimeline_timeline** out);

void margen_animtimeline_timeline_retain(margen_animtimeline_timeline* handle);

void margen_animtimeline_timeline_release(margen_animtimeline_timeline* handle);

/*
 * 0: a document timeline, 1: a scroll timeline, 2: a view timeline.
 */
int margen_animtimeline_timeline_kind(margen_animtimeline_timeline* handle);

/*
 * The axis of a scroll or view timeline (as above), or -1.
 */
int margen_animtimeline_timeline_axis(margen_animtimeline_timeline* handle);

/*
 * The scroll container that a scroll or view timeline follows, and the subject of a view timeline: owning node handles, or null.
 */
margen_dom_node* margen_animtimeline_timeline_source(margen_animtimeline_timeline* handle);

margen_dom_node* margen_animtimeline_timeline_subject(margen_animtimeline_timeline* handle);

/*
 * timeline.currentTime.
 */
void margen_animtimeline_timeline_time(margen_animtimeline_timeline* handle, margen_animtimeline_time* out);

/*
 * startOffset and endOffset of a view timeline, in CSS pixels. Returns 1, or 0 for another timeline or an inactive one.
 */
int margen_animtimeline_timeline_offsets(margen_animtimeline_timeline* handle, double* start, double* end);

/*
 * animation.timeline: an owning handle, or null. The setter takes null for no timeline.
 */
margen_animtimeline_timeline* margen_animtimeline_timeline_of(margen_animtimeline_animation* handle);

void margen_animtimeline_set_timeline(margen_animtimeline_animation* handle, margen_animtimeline_timeline* timeline);

/*
 * animation.rangeStart (is_end 0) and animation.rangeEnd (is_end 1), as CSS text: "normal", "25%", "entry 10px". The text is owned.
 * The setter returns 0 or the exception code + 1: a TypeError for text that is not an animation range.
 */
void margen_animtimeline_range(margen_animtimeline_animation* handle, int is_end, char** text, size_t* length);

int margen_animtimeline_set_range(margen_animtimeline_animation* handle, int is_end, const char* text, size_t length);

/*
 * animation.currentTime (is_start 0) and animation.startTime (is_start 1), with their unit. The setter returns 0 or the exception
 * code + 1: a TypeError for a time that is not in the unit of the animation's timeline.
 */
void margen_animtimeline_time_of(margen_animtimeline_animation* handle, int is_start, margen_animtimeline_time* out);

int margen_animtimeline_set_time_of(margen_animtimeline_animation* handle, int is_start, margen_animtimeline_time time);

/*
 * animation.overallProgress: returns 1 and sets *progress, or returns 0 for null.
 */
int margen_animtimeline_overall_progress(margen_animtimeline_animation* handle, double* progress);

/* ---- Geometry the host gives ---- */

/*
 * For a host that scrolls or lays out the document itself. An element, or a document for its scrolling element, is a scroll container
 * with this geometry; an element has this box. Null takes it back. What the host gives comes before what a layout of the document
 * says. It counts from the next update. A call with a number that is infinite, not a number or outside the range of a float does nothing.
 */
void margen_animtimeline_set_scroll_container(margen_dom_node* node, const margen_animtimeline_scroll_container* container);

void margen_animtimeline_set_box(margen_dom_node* element, const margen_animtimeline_box* box);

/*
 * The strings and arrays returned here are allocated here, so they are freed here.
 */
void margen_animtimeline_string_free(char* string);

void margen_animtimeline_list_free(margen_animtimeline_animation** list);

void margen_animtimeline_events_free(margen_animtimeline_event* events);

void margen_animtimeline_keyframes_free(margen_animtimeline_computed_keyframe* keyframes, size_t count);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_ANIMTIMELINE_H */
