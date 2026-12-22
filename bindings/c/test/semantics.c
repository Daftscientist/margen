/*
 * C semantics: what a C program must know to use the library without a leak or a crash, written as a C program would use
 * it, and run under AddressSanitizer and UndefinedBehaviorSanitizer where the compiler has them (run.sh). The shared
 * suite (conformance.c) checks that C behaves like every other language; this checks the things only C has: who owns
 * what, what is valid after what, and what happens when threads share a document (docs/BINDINGS.md, sections 2, 8, 9
 * and 18).
 *
 *     semantics
 *
 * Exits 0 when every check holds. Each check is a function; a failed assertion prints where and stops the run.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#define _POSIX_C_SOURCE 200809L

#include <margen/margen.h>

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition); \
            exit(1); \
        } \
    } while (0)

#define OK(call) CHECK((call) == MARGEN_OK)

static margen_str str(const char* text) { return (margen_str) { text, strlen(text) }; }

/* The text of a string the library returned, copied so the string can be freed at once. */
static char* take(margen_string string)
{
    char* copy = malloc(string.len + 1);
    if (string.len)
        memcpy(copy, string.data, string.len);
    copy[string.len] = 0;
    margen_string_free(string);
    return copy;
}

static margen_document* new_document(void)
{
    margen_window* window = NULL;
    OK(margen_window_new(NULL, &window));
    margen_document* document = margen_window_document(window);
    margen_window_release(window);
    return document;
}

static margen_element* new_element(margen_document* document, const char* name)
{
    margen_element* element = NULL;
    OK(margen_document_create_element(document, str(name), NULL, &element));
    return element;
}

/* ---- Ownership ------------------------------------------------------------------------------------------------- */

/* Every function that returns a handle returns a reference the caller owns and must release. */
static void a_returned_handle_is_owned_and_released_once(void)
{
    int before = margen_testing_live_objects();
    margen_document* document = new_document();
    margen_element* element = new_element(document, "div");
    CHECK(margen_testing_live_objects() == before + 2);
    margen_element_release(element);
    CHECK(margen_testing_live_objects() == before + 1); /* an element nobody holds is freed */
    margen_document_release(document);
    CHECK(margen_testing_live_objects() == before);
}

/* retain adds a reference; the object lives until the last is released, in any order. */
static void retain_keeps_an_object_alive(void)
{
    int before = margen_testing_live_objects();
    margen_document* document = new_document();
    margen_element* element = new_element(document, "p");
    margen_element* second = margen_element_retain(element);
    CHECK((void*)second == (void*)element); /* every handle of one object is the same pointer (section 12) */
    margen_element_release(element);
    char* name = take(margen_element_tag_name(second));
    CHECK(!strcmp(name, "P")); /* still valid: the second reference holds it */
    free(name);
    margen_element_release(second);
    margen_document_release(document);
    CHECK(margen_testing_live_objects() == before);
}

/* A document handle outlives the window that made it, and the tree keeps what is appended alive. */
static void the_document_outlives_its_window_and_the_tree_keeps_children(void)
{
    int before = margen_testing_live_objects();
    margen_window* window = NULL;
    OK(margen_window_new(NULL, &window));
    margen_document* document = margen_window_document(window);
    margen_window_release(window); /* use after the window is gone: the document is its own reference */
    margen_element* paragraph = new_element(document, "p");
    margen_node* appended = NULL;
    OK(margen_node_append_child((margen_node*)document, (margen_node*)paragraph, &appended));
    margen_node_release(appended);
    margen_element_release(paragraph);
    CHECK(margen_testing_live_objects() == before + 2); /* document and the paragraph the document holds */
    margen_node* first = margen_node_first_child((margen_node*)document);
    CHECK(first != NULL);
    margen_node_release(first);
    margen_document_release(document);
    CHECK(margen_testing_live_objects() == before);
}

/* A downcast borrows: it returns the same object without a reference of its own, and the caller retains if it keeps it. */
static void a_downcast_borrows(void)
{
    int before = margen_testing_live_objects();
    margen_document* document = new_document();
    margen_element* element = new_element(document, "span");
    margen_element* again = margen_element_downcast((margen_event_target*)element);
    CHECK(again == element);
    CHECK(margen_element_downcast((margen_event_target*)document) == NULL); /* a document is not an element */
    margen_element_release(element); /* the downcast added nothing, so one release frees it */
    CHECK(margen_testing_live_objects() == before + 1);
    margen_document_release(document);
    CHECK(margen_testing_live_objects() == before);
}

/* NULL handles are accepted where the library says so, and releasing NULL does nothing. */
static void null_is_safe_to_release(void)
{
    margen_element_release(NULL);
    margen_node_release(NULL);
    margen_document_release(NULL);
}

/* ---- Strings and errors ---------------------------------------------------------------------------------------- */

static void strings_are_owned_and_utf8_with_a_length(void)
{
    int strings_before = margen_testing_live_strings();
    margen_document* document = new_document();
    margen_element* element = new_element(document, "div");
    const char* text = "h\xc3\xa9llo \xe2\x82\xac";
    OK(margen_element_set_attribute(element, str("data-x"), str(text)));
    margen_string value = { 0 };
    OK(margen_element_get_attribute(element, str("data-x"), &value));
    CHECK(value.len == strlen(text));
    CHECK(memcmp(value.data, text, value.len) == 0);
    CHECK(margen_testing_live_strings() == strings_before + 1);
    margen_string_free(value);
    CHECK(margen_testing_live_strings() == strings_before);
    OK(margen_element_get_attribute(element, str("missing"), &value));
    CHECK(value.data == NULL); /* null is not the empty string */
    margen_string_free(value); /* freeing the null string is allowed */
    margen_element_release(element);
    margen_document_release(document);
}

static void a_failure_leaves_a_status_and_a_per_thread_error(void)
{
    margen_document* document = new_document();
    margen_element* element = NULL;
    margen_status status = margen_document_create_element(document, str("two words"), NULL, &element);
    CHECK(status == MARGEN_INVALID_CHARACTER_ERR);
    CHECK(element == NULL); /* nothing is returned, so nothing is owned */
    char* name = take(margen_last_error_name());
    CHECK(!strcmp(name, "InvalidCharacterError"));
    free(name);
    char* message = take(margen_last_error_message());
    CHECK(strlen(message) > 0);
    free(message);
    margen_document_release(document);
}

/* ---- Callbacks ------------------------------------------------------------------------------------------------- */

typedef struct heard {
    atomic_int count;
    atomic_int freed;
    pthread_t thread;
} heard;

static void on_event(void* user_data, margen_event* event)
{
    heard* h = user_data;
    (void)event;
    h->thread = pthread_self();
    atomic_fetch_add(&h->count, 1);
}

static void free_heard(void* user_data)
{
    heard* h = user_data;
    atomic_fetch_add(&h->freed, 1);
}

/* The library frees the callback's user data exactly once, when the listener is gone and nothing can call it. */
static void user_data_is_freed_once_when_the_listener_is_gone(void)
{
    heard h = { 0 };
    margen_document* document = new_document();
    margen_element* element = new_element(document, "div");
    margen_event_listener* listener = margen_event_listener_new(on_event, &h, free_heard);
    OK(margen_event_target_add_event_listener((margen_event_target*)element, str("ping"), listener, NULL));
    margen_event_listener_release(listener); /* the element's list holds the listener now */
    CHECK(atomic_load(&h.freed) == 0);
    margen_event* event = NULL;
    OK(margen_event_new(str("ping"), NULL, &event));
    bool result = false;
    OK(margen_event_target_dispatch_event((margen_event_target*)element, event, &result));
    CHECK(atomic_load(&h.count) == 1);
    CHECK(pthread_equal(h.thread, pthread_self())); /* a callback runs on the thread whose call caused it */
    margen_event_release(event);
    margen_element_release(element); /* the element goes, its listeners with it */
    margen_document_release(document);
    CHECK(atomic_load(&h.freed) == 1);
}

/* ---- Threads (section 18) -------------------------------------------------------------------------------------- */

enum { THREADS = 8, TOKENS = 40 };

typedef struct shared {
    margen_document* document;
    margen_dom_token_list* tokens;
    pthread_barrier_t start;
} shared;

typedef struct worker {
    shared* shared;
    int index;
} worker;

static void* add_tokens(void* argument)
{
    worker* w = argument;
    pthread_barrier_wait(&w->shared->start);
    for (int n = 0; n < TOKENS; n++) {
        char token[32];
        snprintf(token, sizeof token, "t%d-%d", w->index, n);
        margen_element* child = NULL;
        CHECK(margen_document_create_element(w->shared->document, str("p"), NULL, &child) == MARGEN_OK);
        margen_str one = str(token);
        CHECK(margen_dom_token_list_add(w->shared->tokens, (margen_str_slice) { &one, 1 }) == MARGEN_OK);
        margen_element_release(child);
    }
    return NULL;
}

/* Any thread may call anything: eight threads build into one document at once. */
static void many_threads_share_one_document(void)
{
    int before = margen_testing_live_objects();
    shared s;
    s.document = new_document();
    margen_element* root = new_element(s.document, "div");
    s.tokens = margen_element_class_list(root);
    pthread_barrier_init(&s.start, NULL, THREADS);
    pthread_t threads[THREADS];
    worker workers[THREADS];
    for (int i = 0; i < THREADS; i++) {
        workers[i] = (worker) { &s, i };
        CHECK(pthread_create(&threads[i], NULL, add_tokens, &workers[i]) == 0);
    }
    for (int i = 0; i < THREADS; i++)
        pthread_join(threads[i], NULL);
    pthread_barrier_destroy(&s.start);
    CHECK(margen_dom_token_list_length(s.tokens) == THREADS * TOKENS);
    margen_dom_token_list_release(s.tokens);
    margen_element_release(root);
    margen_document_release(s.document);
    CHECK(margen_testing_live_objects() == before);
}

static void* dispatch_ping(void* argument)
{
    margen_event_target* target = argument;
    margen_event* event = NULL;
    CHECK(margen_event_new(str("ping"), NULL, &event) == MARGEN_OK);
    bool result = false;
    CHECK(margen_event_target_dispatch_event(target, event, &result) == MARGEN_OK);
    margen_event_release(event);
    return (void*)(uintptr_t)pthread_self();
}

/* A listener runs on the thread that dispatched the event, whichever it is. */
static void callbacks_are_delivered_on_the_calling_thread(void)
{
    heard h = { 0 };
    margen_document* document = new_document();
    margen_element* element = new_element(document, "div");
    margen_event_listener* listener = margen_event_listener_new(on_event, &h, free_heard);
    OK(margen_event_target_add_event_listener((margen_event_target*)element, str("ping"), listener, NULL));
    margen_event_listener_release(listener);
    pthread_t thread;
    CHECK(pthread_create(&thread, NULL, dispatch_ping, element) == 0);
    pthread_join(thread, NULL);
    CHECK(atomic_load(&h.count) == 1);
    CHECK(!pthread_equal(h.thread, pthread_self())); /* it ran on the dispatching thread, not on this one */
    CHECK(pthread_equal(h.thread, thread));
    margen_element_release(element);
    margen_document_release(document);
    CHECK(atomic_load(&h.freed) == 1);
}

static void* release_from_here(void* handle)
{
    margen_element_release(handle);
    return NULL;
}

static void* queue_release(void* handle)
{
    margen_release_later(handle, (margen_release_fn)margen_element_release);
    return NULL;
}

/* A finaliser thread may release at once (the call is handed over) or queue the release for the host to drain. */
static void releases_from_other_threads_work_both_ways(void)
{
    int before = margen_testing_live_objects();
    margen_document* document = new_document();
    margen_element* a = new_element(document, "a");
    margen_element* b = new_element(document, "b");
    pthread_t thread;
    pthread_create(&thread, NULL, release_from_here, a);
    pthread_join(thread, NULL);
    CHECK(margen_testing_live_objects() == before + 2); /* a is gone; b and the document remain */
    pthread_create(&thread, NULL, queue_release, b);
    pthread_join(thread, NULL);
    CHECK(margen_testing_pending_releases() == 1);
    CHECK(margen_testing_live_objects() == before + 2); /* queued, not yet released */
    CHECK(margen_drain_release_queue() == 1); /* any thread may drain */
    CHECK(margen_testing_pending_releases() == 0);
    CHECK(margen_testing_live_objects() == before + 1);
    margen_document_release(document);
    CHECK(margen_testing_live_objects() == before);
}

static void count_children(void* context)
{
    margen_document* document = context;
    for (int i = 0; i < 100; i++) {
        margen_element* child = NULL;
        CHECK(margen_document_create_element(document, str("i"), NULL, &child) == MARGEN_OK);
        margen_element_release(child);
    }
}

/* A job runs on the document thread, where every call it makes is direct. */
static void a_job_runs_on_the_document_thread(void)
{
    margen_document* document = new_document();
    CHECK(margen_run_on_document_thread(count_children, document));
    margen_document_release(document);
}

/* ---- Cost -------------------------------------------------------------------------------------------------- */

#include <time.h>

typedef struct timing {
    margen_dom_token_list* tokens;
    int calls;
    double nanoseconds;
} timing;

static double now_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1e9 + (double)t.tv_nsec;
}

/* Reads the token list's length `calls` times and says how long each took, in nanoseconds. */
static void time_calls(void* context)
{
    timing* t = context;
    unsigned sink = 0;
    for (int i = 0; i < 200; i++)
        sink += margen_dom_token_list_length(t->tokens); /* warm up */
    double started = now_ns();
    for (int i = 0; i < t->calls; i++)
        sink += margen_dom_token_list_length(t->tokens);
    t->nanoseconds = (now_ns() - started) / t->calls;
    CHECK(sink != 1u); /* keeps the loop */
}

static void* time_calls_thread(void* context)
{
    time_calls(context);
    return NULL;
}

/* What one call costs on the document thread (inside a job) and from another thread (handed over). Printed, and the run
 * records it (docs/BINDINGS.md, "Cost of a call"). */
static void what_a_call_costs(void)
{
    margen_document* document = new_document();
    margen_element* element = new_element(document, "div");
    timing on = { margen_element_class_list(element), 200000, 0 };
    timing off = { on.tokens, 5000, 0 };
    CHECK(margen_run_on_document_thread(time_calls, &on));
    pthread_t thread;
    CHECK(pthread_create(&thread, NULL, time_calls_thread, &off) == 0);
    pthread_join(thread, NULL);
    printf("c per call, classList.length: %.0f ns on the document thread, %.0f ns from another thread\n", on.nanoseconds, off.nanoseconds);
    CHECK(off.nanoseconds < 1e6);
    margen_dom_token_list_release(on.tokens);
    margen_element_release(element);
    margen_document_release(document);
}

int main(void)
{
    CHECK(margen_init());
    margen_testing_enable();
    a_returned_handle_is_owned_and_released_once();
    retain_keeps_an_object_alive();
    the_document_outlives_its_window_and_the_tree_keeps_children();
    a_downcast_borrows();
    null_is_safe_to_release();
    strings_are_owned_and_utf8_with_a_length();
    a_failure_leaves_a_status_and_a_per_thread_error();
    user_data_is_freed_once_when_the_listener_is_gone();
    many_threads_share_one_document();
    callbacks_are_delivered_on_the_calling_thread();
    releases_from_other_threads_work_both_ways();
    a_job_runs_on_the_document_thread();
    what_a_call_costs();
    CHECK(margen_testing_live_objects() == 0);
    CHECK(margen_testing_live_strings() == 0);
    CHECK(margen_testing_wrong_thread_calls() == 0);
    printf("c semantics: all checks passed\n");
    return 0;
}
