/*
 * The Load engine through the C API, against libmargen: the shared page of bindings/conformance/loading, whose parts a
 * load hook reads from that directory, and hooks that misbehave.
 *
 *     loading DIRECTORY
 *
 * The test double loads nothing, so this runs against the engine only (bindings/conformance/run-engine.sh).
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#define _POSIX_C_SOURCE 200809L

#include <margen/margen.h>

#include "json.h"

#include <pthread.h>
#include <time.h>

static int failures;
static const char* directory;

static bool check(bool condition, const char* what)
{
    if (!condition) {
        fprintf(stderr, "c loading: %s\n", what);
        failures++;
    }
    return condition;
}

/* Reports a failed call, with the library's error. */
static bool ok(margen_status status, const char* what)
{
    if (status == MARGEN_OK)
        return true;
    margen_string message = margen_last_error_message();
    fprintf(stderr, "c loading: %s: status %d, %s\n", what, (int)status, message.data ? message.data : "");
    margen_string_free(message);
    failures++;
    return false;
}

static margen_str text(const char* s)
{
    margen_str result = { s, strlen(s) };
    return result;
}

/* A file of the page, or NULL if there is none. */
static char* read_file(const char* name, size_t* length)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", directory, name);
    FILE* file = fopen(path, "rb");
    if (!file)
        return NULL;
    char* bytes = malloc(1 << 20);
    *length = fread(bytes, 1, (1 << 20) - 1, file);
    bytes[*length] = '\0';
    fclose(file);
    return bytes;
}

static margen_window* make_window(const char* html, margen_load_hook* hook, uint64_t request_timeout)
{
    const margen_engine engines[] = { MARGEN_ENGINE_STYLE, MARGEN_ENGINE_LAYOUT, MARGEN_ENGINE_LOAD };
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = text(html);
    init.base_url = text("https://example.com/");
    init.width = 800;
    init.engines = engines;
    init.engine_count = 3;
    init.load_hook = hook;
    if (request_timeout)
        init.load_limits[MARGEN_LOAD_LIMIT_REQUEST_TIMEOUT] = request_timeout;
    margen_window* window = NULL;
    ok(margen_window_new(&init, &window), "margen_window_new");
    return window;
}

static margen_html_element* find(margen_window* window, const char* selector)
{
    margen_document* document = margen_window_document(window);
    margen_element* element = NULL;
    ok(margen_document_query_selector(document, text(selector), &element), selector);
    margen_document_release(document);
    check(element, selector);
    return element ? margen_html_element_downcast((margen_event_target*)element) : NULL;
}

static bool has_rect(margen_window* window, const char* selector, const double* want)
{
    margen_html_element* element = find(window, selector);
    margen_dom_rect* rect = NULL;
    if (!element || !ok(margen_element_get_bounding_client_rect((margen_element*)element, &rect), selector))
        return false;
    margen_dom_rect_read_only* r = (margen_dom_rect_read_only*)rect;
    double got[4] = { margen_dom_rect_read_only_x(r), margen_dom_rect_read_only_y(r), margen_dom_rect_read_only_width(r), margen_dom_rect_read_only_height(r) };
    bool same = !memcmp(got, want, sizeof got);
    if (!same) {
        fprintf(stderr, "c loading: %s is [%g, %g, %g, %g], not [%g, %g, %g, %g]\n", selector, got[0], got[1], got[2], got[3], want[0], want[1], want[2], want[3]);
        failures++;
    }
    margen_dom_rect_release(rect);
    margen_html_element_release(element);
    return same;
}

/* ---- The shared page ---------------------------------------------------------------------------------------------- */

typedef struct site {
    const json* types;
    char asked[64][64];
    size_t count;
    pthread_t thread;
} site;

static void answer_from_directory(void* user_data, const margen_load_request* request, margen_load_reply* reply)
{
    site* page = user_data;
    char url[256] = "";
    margen_load_request_url(request, url, sizeof url - 1);
    const char* name = url + strlen("https://example.com/");
    check(pthread_equal(page->thread, pthread_self()), "the hook runs on the thread that waits for the page");
    if (check(page->count < 64 && strlen(name) < sizeof page->asked[0], "a request of the page"))
        strcpy(page->asked[page->count++], name);
    size_t length = 0;
    char* body = read_file(name, &length);
    margen_load_response* response = margen_load_response_new(body ? 200 : 404);
    if (body) {
        const char* extension = strrchr(name, '.');
        margen_load_response_set_header(response, text("Content-Type"), text(json_get_string(page->types, extension ? extension + 1 : "")));
        margen_load_response_set_body(response, (const uint8_t*)body, length);
        free(body);
    }
    margen_load_reply_send(reply, response);
}

static int compare_names(const void* a, const void* b)
{
    return strcmp(a, b);
}

static void count_event(void* user_data, margen_event* event)
{
    (void)event;
    ++*(int*)user_data;
}

static void check_page(margen_window* window, const json* expected)
{
    const json* rects = json_get(expected, "boundingClientRect");
    for (size_t i = 0; i < rects->length; i++) {
        double want[4];
        for (size_t n = 0; n < 4; n++)
            want[n] = rects->items[i].items[n].number;
        has_rect(window, rects->keys[i], want);
    }
    const json* natural = json_get(expected, "natural");
    for (size_t i = 0; i < natural->length; i++) {
        margen_html_element* element = find(window, natural->keys[i]);
        margen_html_image_element* image = element ? margen_html_image_element_downcast((margen_event_target*)element) : NULL;
        check(image && margen_html_image_element_natural_width(image) == natural->items[i].items[0].number
                && margen_html_image_element_natural_height(image) == natural->items[i].items[1].number,
            natural->keys[i]);
        if (element)
            margen_html_element_release(element);
    }
}

static void test_the_shared_page(const json* expected)
{
    size_t length = 0;
    char* html = read_file("index.html", &length);
    if (!check(html, "index.html is there"))
        return;
    site page = { json_get(expected, "types"), { { 0 } }, 0, pthread_self() };
    margen_load_hook* hook = margen_load_hook_new(answer_from_directory, &page, NULL);
    margen_load_recording* recording = margen_load_recording_new();
    margen_load_controls* controls = margen_load_controls_new(hook);
    ok(margen_load_controls_record(controls, recording), "record");
    margen_load_hook* recorder = margen_load_controls_hook(controls);

    margen_window* window = make_window(html, recorder, 0);
    margen_document* document = margen_window_document(window);
    check(margen_document_get_ready_state(document) == MARGEN_DOCUMENT_READY_STATE_INTERACTIVE, "the page is not loaded before it is waited for");
    check(!page.count, "making the window calls no hook");
    int loads = 0;
    margen_event_listener* listener = margen_event_listener_new(count_event, &loads, NULL);
    margen_event_target* target = margen_window_event_target(window);
    ok(margen_event_target_add_event_listener(target, text("load"), listener, NULL), "addEventListener");
    ok(margen_window_loaded(window), "margen_window_loaded");
    check(margen_document_get_ready_state(document) == MARGEN_DOCUMENT_READY_STATE_COMPLETE, "the page is complete");
    check(loads == 1, "the window's load event fires once");
    bool loaded = false;
    ok(margen_window_poll_loaded(window, &loaded), "margen_window_poll_loaded");
    check(loaded, "there is nothing left to load");

    const json* requests = json_get(expected, "requests");
    qsort(page.asked, page.count, sizeof page.asked[0], compare_names);
    if (check(page.count == requests->length, "each part of the page is asked for once"))
        for (size_t i = 0; i < page.count; i++)
            check(!strcmp(page.asked[i], requests->items[i].string), requests->items[i].string);
    check_page(window, expected);

    /* Again from the recording's bytes, without the directory. */
    size_t size = margen_load_recording_save(recording, NULL, 0);
    uint8_t* bytes = malloc(size);
    margen_load_recording_save(recording, bytes, size);
    margen_load_recording* kept = NULL;
    ok(margen_load_recording_load(bytes, size, &kept), "margen_load_recording_load");
    free(bytes);
    size_t asked = page.count;
    margen_load_hook* replay = margen_load_recording_replay(kept);
    margen_window* again = make_window(html, replay, 0);
    ok(margen_window_loaded(again), "margen_window_loaded of the replay");
    check(page.count == asked, "a replay asks the recording only");
    check_page(again, expected);

    margen_window_release(again);
    margen_load_hook_release(replay);
    margen_load_recording_release(kept);
    margen_event_listener_release(listener);
    margen_event_target_release(target);
    margen_document_release(document);
    margen_window_release(window);
    margen_load_hook_release(recorder);
    margen_load_controls_release(controls);
    margen_load_recording_release(recording);
    margen_load_hook_release(hook);
    free(html);
}

/* ---- Hooks that answer later, never, twice, and after the window ---------------------------------------------------- */

static const char SHEET[] = "<!doctype html><link rel=stylesheet href=a.css><p>x</p>";

static margen_load_response* sheet(const char* css)
{
    margen_load_response* response = margen_load_response_new(200);
    margen_load_response_set_header(response, text("Content-Type"), text("text/css"));
    margen_load_response_set_body(response, (const uint8_t*)css, strlen(css));
    return response;
}

static void keep(void* user_data, const margen_load_request* request, margen_load_reply* reply)
{
    (void)request;
    *(margen_load_reply**)user_data = reply;
}

static void* answer_after_a_moment(void* reply)
{
    struct timespec moment = { 0, 30 * 1000 * 1000 };
    nanosleep(&moment, NULL);
    margen_load_reply_send(reply, sheet("p { width: 90px; height: 20px }"));
    return NULL;
}

static void start_a_thread(void* user_data, const margen_load_request* request, margen_load_reply* reply)
{
    (void)request;
    pthread_create(user_data, NULL, answer_after_a_moment, reply);
}

static void answer_with_the_window(void* user_data, const margen_load_request* request, margen_load_reply* reply)
{
    (void)request;
    /* The engine is free while the hook runs: a hook that called it from the engine's own wait would never return. */
    margen_html_element* paragraph = find(*(margen_window**)user_data, "p");
    ok(margen_element_set_attribute((margen_element*)paragraph, text("class"), text("asked")), "setAttribute in the hook");
    margen_html_element_release(paragraph);
    margen_load_reply_send(reply, sheet(".asked { width: 90px; height: 20px }"));
}

static void test_other_hooks(void)
{
    const double styled[4] = { 8, 16, 90, 20 };

    pthread_t thread;
    margen_load_hook* hook = margen_load_hook_new(start_a_thread, &thread, NULL);
    margen_window* window = make_window(SHEET, hook, 0);
    ok(margen_window_loaded(window), "an answer from another thread");
    pthread_join(thread, NULL);
    has_rect(window, "p", styled);
    margen_window_release(window);
    margen_load_hook_release(hook);

    window = NULL;
    hook = margen_load_hook_new(answer_with_the_window, &window, NULL);
    window = make_window(SHEET, hook, 0);
    ok(margen_window_loaded(window), "a hook that uses the window");
    has_rect(window, "p", styled);
    margen_window_release(window);
    margen_load_hook_release(hook);

    /* Never answered: the request's time limit ends it. The answer that comes after it, and after the window, is ignored. */
    margen_load_reply* late = NULL;
    hook = margen_load_hook_new(keep, &late, NULL);
    window = make_window(SHEET, hook, 50);
    ok(margen_window_loaded(window), "a hook that never answers");
    margen_document* document = margen_window_document(window);
    check(margen_document_get_ready_state(document) == MARGEN_DOCUMENT_READY_STATE_COMPLETE, "the page is complete without its sheet");
    margen_document_release(document);
    margen_window_release(window);
    margen_load_hook_release(hook);
    if (check(late, "the hook was called"))
        margen_load_reply_send(late, sheet("p { width: 1px }"));

    /* The engine without a hook is refused, with what to add. */
    const margen_engine engine = MARGEN_ENGINE_LOAD;
    margen_window_init init;
    margen_window_init_default(&init);
    init.engines = &engine;
    init.engine_count = 1;
    window = NULL;
    check(margen_window_new(&init, &window) != MARGEN_OK && !window, "MARGEN_ENGINE_LOAD needs a hook");
    margen_string message = margen_last_error_message();
    check(message.data && strstr(message.data, "load_hook"), "the error names margen_window_init.load_hook");
    margen_string_free(message);
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s DIRECTORY\n", argv[0]);
        return 2;
    }
    directory = argv[1];
    if (!margen_init()) {
        fprintf(stderr, "the engine belongs to another thread\n");
        return 2;
    }
    margen_testing_enable();
    char path[1024];
    snprintf(path, sizeof path, "%s/expected.json", directory);
    json expected = json_read_file(path);
    test_the_shared_page(&expected);
    test_other_hooks();
    json_free(&expected);
    check(!margen_testing_live_objects(), "no engine object leaked");
    check(!margen_testing_live_strings(), "no string leaked");
    printf("c loading: %d failures\n", failures);
    return failures ? 1 : 0;
}
