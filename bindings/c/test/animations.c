/*
 * Runs the shared animation cases (bindings/conformance/animations.json) through the C API, against libmargen: CSS
 * animations, transitions and element.animate() on the clock of a window that runs the Animations engine.
 *
 *     animations ANIMATIONS.json
 *
 * The test double has no animations, so this runs against the engine only (bindings/conformance/run-engine.sh).
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include <margen/margen.h>

#include "json.h"

#include <math.h>
#include <stdarg.h>

#define MAX_KEYFRAMES 8
#define MAX_PROPERTIES 8

static const char* const event_types[] = { "animationstart", "animationiteration", "animationend", "animationcancel", "transitionrun", "transitionstart",
    "transitionend", "transitioncancel" };
static const char* const play_states[] = { "idle", "running", "paused", "finished" };
static const char* const fill_modes[] = { "none", "forwards", "backwards", "both", "auto" };
static const char* const directions[] = { "normal", "reverse", "alternate", "alternate-reverse" };

static const char* case_id;
static int failures;

/* What a case works on. */
typedef struct state {
    margen_window* window;
    margen_document* document;
    margen_animation* animation; /* the one of the last "animate" or "animationOf" step */
    char events[1024]; /* "type id" of each event since the last "events" step, each with a newline */
} state;

static void failed(const char* format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    fprintf(stderr, "c animations: %s: ", case_id);
    vfprintf(stderr, format, arguments);
    fprintf(stderr, "\n");
    va_end(arguments);
    failures++;
}

/* Reports a failed call, with the library's error. Returns whether it succeeded. */
static bool ok(margen_status status, const char* what)
{
    if (status == MARGEN_OK)
        return true;
    margen_string message = margen_last_error_message();
    failed("%s: status %d, %s", what, (int)status, message.data ? message.data : "");
    margen_string_free(message);
    return false;
}

static margen_str text(const char* s)
{
    margen_str result = { s, strlen(s) };
    return result;
}

static const char* get(const json* object, const char* key)
{
    const char* value = json_get_string(object, key);
    if (!value)
        failed("the case has no \"%s\"", key);
    return value ? value : "";
}

static int index_of(const char* const* names, size_t count, const char* name)
{
    for (size_t i = 0; i < count; i++) {
        if (!strcmp(names[i], name))
            return (int)i;
    }
    failed("unknown name \"%s\"", name);
    return 0;
}

static margen_element* find(const state* s, const char* selector)
{
    margen_element* element = NULL;
    if (ok(margen_document_query_selector(s->document, text(selector), &element), selector) && !element)
        failed("no element matches %s", selector);
    return element;
}

/* Compares a string from the engine and frees it. */
static void take_string(const char* what, margen_string got, const char* want)
{
    if (!got.data || strcmp(got.data, want))
        failed("%s is %s, not %s", what, got.data ? got.data : "null", want);
    margen_string_free(got);
}

static void expect_number(const char* what, margen_optional_f64 got, const json* want)
{
    bool wanted = want->kind == JSON_NUMBER;
    if (got.has_value != wanted || (wanted && fabs(got.value - want->number) > 1e-9))
        failed("%s is %s %g, not %s %g", what, got.has_value ? "" : "null", got.value, wanted ? "" : "null", want->number);
}

/* Compares a time (a number of milliseconds, the text of a percentage, or none) and frees it. */
static void expect_time(const char* what, margen_f64_or_string_result got, const json* want)
{
    if (got.tag == MARGEN_F64_OR_STRING_STRING) {
        if (want->kind != JSON_STRING || strcmp(got.value.string.data, want->string))
            failed("%s is %s, not %s", what, got.value.string.data, want->kind == JSON_STRING ? want->string : "a text");
    } else {
        margen_optional_f64 milliseconds = { got.tag == MARGEN_F64_OR_STRING_F64, 0 };
        if (milliseconds.has_value)
            milliseconds.value = got.value.f64_value;
        expect_number(what, milliseconds, want);
    }
    margen_f64_or_string_result_clear(&got);
}

static margen_optional_f64 number(double value)
{
    margen_optional_f64 result = { true, value };
    return result;
}

static void heard(void* user_data, margen_event* event)
{
    state* s = user_data;
    margen_string type = margen_event_type(event);
    margen_event_target* target = margen_event_get_target(event);
    margen_element* element = target ? margen_element_downcast(target) : NULL;
    size_t used = strlen(s->events);
    if (element) {
        margen_string id = margen_element_id(element);
        snprintf(s->events + used, sizeof(s->events) - used, "%s %s\n", type.data, id.data);
        margen_string_free(id);
    } else {
        failed("%s has no element as its target", type.data);
    }
    margen_string_free(type);
    if (target)
        margen_event_target_release(target);
}

/* element.animate() with what a step describes. The properties of `keyframes` are the object's keys, in its order. */
static margen_status animate(margen_element* element, const json* step, margen_animation** result)
{
    static margen_keyframe keyframes[MAX_KEYFRAMES];
    static margen_keyframe_property properties[MAX_KEYFRAMES][MAX_PROPERTIES];
    const json* list = json_get(step, "keyframes");
    size_t count = list ? list->length : 0;
    if (count > MAX_KEYFRAMES)
        failed("more keyframes than this program has room for");
    for (size_t i = 0; i < count && i < MAX_KEYFRAMES; i++) {
        margen_keyframe_default(&keyframes[i]);
        const json* offset = json_get(&list->items[i], "offset");
        if (offset)
            keyframes[i].offset = number(offset->number);
        const char* easing = json_get_string(&list->items[i], "easing");
        if (easing)
            keyframes[i].easing = text(easing);
        const json* named = json_get(&list->items[i], "properties");
        size_t used = 0;
        for (; named && used < named->length && used < MAX_PROPERTIES; used++) {
            margen_keyframe_property_default(&properties[i][used]);
            properties[i][used].name = text(named->keys[used]);
            properties[i][used].value = text(named->items[used].string);
        }
        keyframes[i].properties.items = properties[i];
        keyframes[i].properties.len = used;
    }

    margen_f64_or_keyframe_animation_options options = { MARGEN_F64_OR_KEYFRAME_ANIMATION_OPTIONS_F64, { 0 } };
    margen_keyframe_animation_options all;
    const json* duration = json_get(step, "duration");
    const json* given = json_get(step, "options");
    if (duration)
        options.value.f64_value = duration->number;
    if (given) {
        margen_keyframe_animation_options_default(&all);
        all.id = text(get(given, "id"));
        all.duration.tag = MARGEN_F64_OR_STRING_F64;
        all.duration.value.f64_value = json_get(given, "duration")->number;
        all.delay = json_get(given, "delay")->number;
        all.iterations = json_get(given, "iterations")->number;
        all.fill = (margen_fill_mode)index_of(fill_modes, 5, get(given, "fill"));
        all.direction = (margen_playback_direction)index_of(directions, 4, get(given, "direction"));
        all.easing = text(get(given, "easing"));
        options.tag = MARGEN_F64_OR_KEYFRAME_ANIMATION_OPTIONS_KEYFRAME_ANIMATION_OPTIONS;
        options.value.keyframe_animation_options = &all;
    }
    margen_keyframe_slice slice = { keyframes, count };
    return margen_element_animate(element, slice, duration || given ? &options : NULL, result);
}

static void check_animation(margen_animation* animation, const json* want)
{
    const char* play_state = play_states[margen_animation_get_play_state(animation)];
    if (strcmp(play_state, get(want, "playState")))
        failed("playState is %s, not %s", play_state, get(want, "playState"));
    if (margen_animation_pending(animation) != json_get(want, "pending")->boolean)
        failed("pending is not as the case says");
    expect_time("startTime", margen_animation_start_time(animation), json_get(want, "startTime"));
    expect_time("currentTime", margen_animation_current_time(animation), json_get(want, "currentTime"));
}

static void check_timing(margen_animation* animation, const json* want)
{
    margen_animation_effect* effect = margen_animation_get_effect(animation);
    margen_computed_effect_timing_result timing;
    if (ok(margen_animation_effect_get_computed_timing(effect, &timing), "getComputedTiming")) {
        /* expect_time frees what it is given, and the struct frees what is left in it. */
        const margen_f64_or_string_result none = { MARGEN_F64_OR_STRING_NONE, { 0 } };
        for (size_t i = 0; i < want->length; i++) {
            const char* name = want->keys[i];
            const json* value = &want->items[i];
            if (!strcmp(name, "delay"))
                expect_number(name, number(timing.delay), value);
            else if (!strcmp(name, "iterations"))
                expect_number(name, number(timing.iterations), value);
            else if (!strcmp(name, "duration"))
                expect_time(name, timing.duration, value), timing.duration = none;
            else if (!strcmp(name, "fill"))
                expect_number(name, number(timing.fill == (margen_fill_mode)index_of(fill_modes, 5, value->string)), &(json) { .kind = JSON_NUMBER, .number = 1 });
            else if (!strcmp(name, "direction"))
                expect_number(name, number(timing.direction == (margen_playback_direction)index_of(directions, 4, value->string)), &(json) { .kind = JSON_NUMBER, .number = 1 });
            else if (!strcmp(name, "easing")) {
                if (strcmp(timing.easing.data, value->string))
                    failed("easing is %s, not %s", timing.easing.data, value->string);
            } else if (!strcmp(name, "endTime"))
                expect_time(name, timing.end_time, value), timing.end_time = none;
            else if (!strcmp(name, "activeDuration"))
                expect_time(name, timing.active_duration, value), timing.active_duration = none;
            else if (!strcmp(name, "localTime"))
                expect_time(name, timing.local_time, value), timing.local_time = none;
            else if (!strcmp(name, "progress"))
                expect_number(name, timing.progress, value);
            else if (!strcmp(name, "currentIteration"))
                expect_number(name, timing.current_iteration, value);
            else
                failed("unknown timing member \"%s\"", name);
        }
        margen_computed_effect_timing_result_clear(&timing);
    }
    margen_animation_effect_release(effect);
}

/* Each keyframe as [offset, computedOffset, easing, number of properties]. */
static void check_keyframes(margen_animation* animation, const json* want)
{
    margen_animation_effect* effect = margen_animation_get_effect(animation);
    margen_keyframe_effect* keyframe_effect = margen_keyframe_effect_downcast(effect);
    margen_computed_keyframe_array list = { NULL, 0 };
    if (!keyframe_effect)
        failed("the effect is not a KeyframeEffect");
    else if (ok(margen_keyframe_effect_get_keyframes(keyframe_effect, &list), "getKeyframes")) {
        if (list.len != want->length)
            failed("there are %zu keyframes, not %zu", list.len, want->length);
        for (size_t i = 0; i < list.len && i < want->length; i++) {
            const json* item = want->items[i].items;
            expect_number("offset", list.items[i].offset, &item[0]);
            expect_number("computedOffset", number(list.items[i].computed_offset), &item[1]);
            if (strcmp(list.items[i].easing.data, item[2].string))
                failed("the easing of keyframe %zu is %s, not %s", i, list.items[i].easing.data, item[2].string);
            expect_number("the number of properties", number((double)list.items[i].properties.len), &item[3]);
        }
        margen_computed_keyframe_array_free(list);
    }
    margen_animation_effect_release(effect);
}

/* A member must fail with the error the case describes. */
static void check_failure(state* s, const json* want)
{
    const char* what = get(want, "what");
    margen_status status = MARGEN_OK;
    if (!strcmp(what, "advance")) {
        status = margen_window_advance(s->window, 0);
    } else {
        margen_element* element = find(s, get(want, "selector"));
        if (!element)
            return;
        margen_animation* animation = NULL;
        margen_animation_array list = { NULL, 0 };
        status = strcmp(what, "animate") ? margen_element_get_animations(element, NULL, &list) : animate(element, want, &animation);
        margen_animation_array_free(list);
        if (animation)
            margen_animation_release(animation);
        margen_element_release(element);
    }
    if (status == MARGEN_OK) {
        failed("%s worked instead of failing", what);
        return;
    }
    margen_string name = margen_last_error_name();
    margen_string message = margen_last_error_message();
    if (strcmp(name.data, get(want, "name")))
        failed("the error is a %s: %s", name.data, message.data);
    const json* says = json_get(want, "says");
    for (size_t i = 0; says && i < says->length; i++) {
        if (!strstr(message.data, says->items[i].string))
            failed("the error does not say \"%s\": %s", says->items[i].string, message.data);
    }
    margen_string_free(name);
    margen_string_free(message);
}

static void run_step(state* s, const char* name, const json* value)
{
    if (!strcmp(name, "advance")) {
        ok(margen_window_advance(s->window, value->number), "margen_window_advance");
    } else if (!strcmp(name, "attribute")) {
        margen_element* element = find(s, get(value, "selector"));
        if (element) {
            ok(margen_element_set_attribute(element, text(get(value, "name")), text(get(value, "value"))), "setAttribute");
            margen_element_release(element);
        }
    } else if (!strcmp(name, "scroll")) {
        margen_element* element = find(s, get(value, "selector"));
        if (element) {
            ok(margen_element_set_scroll_top(element, (int32_t)json_get(value, "top")->number), "scrollTop");
            margen_element_release(element);
        }
    } else if (!strcmp(name, "style")) {
        margen_element* element = find(s, get(value, "selector"));
        margen_css_style_declaration* style = NULL;
        const char* named = json_get_string(value, "pseudo");
        margen_str pseudo = { named, named ? strlen(named) : 0 };
        margen_string got = { NULL, 0 };
        if (element && ok(margen_window_get_computed_style(s->window, element, pseudo, &style), "getComputedStyle")
            && ok(margen_css_style_declaration_get_property_value(style, text(get(value, "property")), &got), "getPropertyValue"))
            take_string(get(value, "property"), got, get(value, "is"));
        if (style)
            margen_css_style_declaration_release(style);
        if (element)
            margen_element_release(element);
    } else if (!strcmp(name, "width")) {
        margen_element* element = find(s, get(value, "selector"));
        margen_dom_rect* rect = NULL;
        if (element && ok(margen_element_get_bounding_client_rect(element, &rect), "getBoundingClientRect")) {
            expect_number("width", number(margen_dom_rect_width(rect)), json_get(value, "is"));
            margen_dom_rect_release(rect);
        }
        if (element)
            margen_element_release(element);
    } else if (!strcmp(name, "animate")) {
        margen_element* element = find(s, get(value, "selector"));
        if (element) {
            ok(animate(element, value, &s->animation), "animate");
            margen_element_release(element);
        }
    } else if (!strcmp(name, "animationOf")) {
        margen_element* element = find(s, value->string);
        margen_animation_array list = { NULL, 0 };
        if (element && ok(margen_element_get_animations(element, NULL, &list), "getAnimations")) {
            if (s->animation)
                margen_animation_release(s->animation);
            s->animation = list.len ? margen_animation_retain(list.items[0]) : NULL;
        }
        margen_animation_array_free(list);
        if (element)
            margen_element_release(element);
    } else if (!strcmp(name, "events")) {
        char wanted[1024] = "";
        for (size_t i = 0; i < value->length; i++)
            snprintf(wanted + strlen(wanted), sizeof(wanted) - strlen(wanted), "%s\n", value->items[i].string);
        if (strcmp(s->events, wanted))
            failed("the events are\n%snot\n%s", s->events, wanted);
        s->events[0] = 0;
    } else if (!strcmp(name, "count")) {
        margen_animation_array list = { NULL, 0 };
        if (ok(margen_document_get_animations(s->document, &list), "document.getAnimations"))
            expect_number("the number of animations", number((double)list.len), value);
        margen_animation_array_free(list);
    } else if (!strcmp(name, "fails")) {
        check_failure(s, value);
    } else if (!s->animation) {
        failed("there is no animation for \"%s\"", name);
    } else if (!strcmp(name, "animation")) {
        check_animation(s->animation, value);
    } else if (!strcmp(name, "timing")) {
        check_timing(s->animation, value);
    } else if (!strcmp(name, "keyframes")) {
        check_keyframes(s->animation, value);
    } else if (!strcmp(name, "currentTime")) {
        margen_f64_or_string time = { MARGEN_F64_OR_STRING_F64, { .f64_value = value->number } };
        if (value->kind == JSON_STRING) {
            time.tag = MARGEN_F64_OR_STRING_STRING;
            time.value.string = text(value->string);
        }
        ok(margen_animation_set_current_time(s->animation, &time), "currentTime");
    } else if (!strcmp(name, "updateTiming")) {
        margen_optional_effect_timing timing;
        margen_optional_effect_timing_default(&timing);
        const json* duration = json_get(value, "duration");
        const json* delay = json_get(value, "delay");
        margen_f64_or_string milliseconds = { MARGEN_F64_OR_STRING_F64, { 0 } };
        if (duration) {
            milliseconds.value.f64_value = duration->number;
            timing.duration = &milliseconds;
        }
        if (delay)
            timing.delay = number(delay->number);
        margen_animation_effect* effect = margen_animation_get_effect(s->animation);
        ok(margen_animation_effect_update_timing(effect, &timing), "updateTiming");
        margen_animation_effect_release(effect);
    } else if (!strcmp(name, "call") && !strcmp(value->string, "pause")) {
        ok(margen_animation_pause(s->animation), "pause");
    } else if (!strcmp(name, "call") && !strcmp(value->string, "reverse")) {
        ok(margen_animation_reverse(s->animation), "reverse");
    } else if (!strcmp(name, "call") && !strcmp(value->string, "cancel")) {
        ok(margen_animation_cancel(s->animation), "cancel");
    } else {
        failed("unknown step \"%s\"", name);
    }
}

static void run_case(const json* c)
{
    margen_engine engines[3] = { MARGEN_ENGINE_STYLE, MARGEN_ENGINE_ANIMATIONS };
    size_t engine_count = 2;
    const json* names = json_get(c, "engines");
    if (names) {
        engine_count = 0;
        for (size_t i = 0; i < names->length && i < 3; i++) {
            const char* name = names->items[i].string;
            engines[engine_count++] = !strcmp(name, "Style") ? MARGEN_ENGINE_STYLE : !strcmp(name, "Layout") ? MARGEN_ENGINE_LAYOUT : MARGEN_ENGINE_ANIMATIONS;
        }
    }
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = text(get(c, "html"));
    init.engines = engines;
    init.engine_count = engine_count;
    state s = { NULL, NULL, NULL, "" };
    if (!ok(margen_window_new(&init, &s.window), "margen_window_new"))
        return;
    s.document = margen_window_document(s.window);
    margen_event_listener* listener = margen_event_listener_new(heard, &s, NULL);
    for (size_t i = 0; i < sizeof(event_types) / sizeof(event_types[0]); i++)
        ok(margen_event_target_add_event_listener((margen_event_target*)s.document, text(event_types[i]), listener, NULL), "addEventListener");
    margen_event_listener_release(listener);

    const json* steps = json_get(c, "steps");
    for (size_t i = 0; steps && i < steps->length; i++)
        run_step(&s, steps->items[i].keys[0], &steps->items[i].items[0]);

    if (s.animation)
        margen_animation_release(s.animation);
    margen_document_release(s.document);
    margen_window_release(s.window);
    if (margen_testing_live_objects())
        failed("%d engine objects leaked", (int)margen_testing_live_objects());
    if (margen_testing_live_strings())
        failed("%d strings leaked", (int)margen_testing_live_strings());
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s ANIMATIONS.json\n", argv[0]);
        return 2;
    }
    if (!margen_init()) {
        fprintf(stderr, "the engine belongs to another thread\n");
        return 2;
    }
    margen_testing_enable();
    json spec = json_read_file(argv[1]);
    const json* cases = json_get(&spec, "cases");
    size_t count = cases ? cases->length : 0;
    for (size_t i = 0; i < count; i++) {
        case_id = json_get_string(&cases->items[i], "id");
        run_case(&cases->items[i]);
    }
    printf("c animations: %zu cases, %d failures\n", count, failures);
    json_free(&spec);
    return failures || !count ? 1 : 0;
}
