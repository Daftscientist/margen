/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * Threads: any thread may use any object, and a listener runs on the thread that dispatched.
 *
 * The engine runs on a thread of its own, the document thread. A call from any other thread is handed to it and waits
 * for the result. margen_run_on_document_thread runs many calls in one hand-over.
 *
 * Build and run: sh examples/c/run.sh LIBRARY
 */
#include "common.h"

#include <pthread.h>

/* What the listener leaves behind for main to read; the listener's user data. */
struct listener_state {
    pthread_t ran_on;
    int ran;
};

/* A listener: the library calls it inside margen_event_target_dispatch_event, on the thread that made that call. */
static void on_profile_viewed(void* user_data, margen_event* event)
{
    struct listener_state* state = user_data;
    (void)event;
    state->ran = 1;
    state->ran_on = pthread_self();
}

/* What another thread is given: the card itself. It reads the heading and writes the number of words on the card. */
static void* count_words(void* card)
{
    margen_element* heading = select_in(card, "h1");
    margen_string text = margen_node_text_content(margen_element_as_node(heading));
    int words = 0, in_word = 0;
    for (size_t i = 0; i < text.len; i++) {
        int space = text.data[i] == ' ' || text.data[i] == '\n' || text.data[i] == '\t';
        if (!space && !in_word)
            words++;
        in_word = !space;
    }
    margen_string_free(text);
    margen_element_release(heading);
    char value[16];
    snprintf(value, sizeof value, "%d", words);
    CHECK(margen_element_set_attribute(card, margen_str_from_cstr("data-words"), margen_str_from_cstr(value)));
    return NULL;
}

static void* dispatch(void* target)
{
    margen_event* event = NULL;
    CHECK(margen_event_new(margen_str_from_cstr("profile-viewed"), NULL, &event));
    bool not_canceled;
    CHECK(margen_event_target_dispatch_event(target, event, &not_canceled));
    margen_event_release(event);
    return NULL;
}

static void* make_a_window(void* result)
{
    margen_window* window = NULL;
    margen_status status = margen_window_new(NULL, &window);
    snprintf(result, 64, "%s", status == MARGEN_OK ? "allowed" : "refused");
    margen_window_release(window);
    return NULL;
}

/* A job for margen_run_on_document_thread: every call in it is direct. */
static void count_to_a_hundred(void* card)
{
    char value[16];
    for (int n = 1; n <= 100; n++) {
        snprintf(value, sizeof value, "%d", n);
        CHECK(margen_element_set_attribute(card, margen_str_from_cstr("data-count"), margen_str_from_cstr(value)));
    }
}

/* A worker drops a reference it was given without waiting for the engine: margen_<interface>_release_later queues the
   release, and a drain of the queue runs it. */
static void* drop_a_reference(void* handle)
{
    margen_element_release_later(handle);
    return NULL;
}

/* Runs function(argument) on a thread of its own and waits for it. */
static pthread_t on_another_thread(void* (*function)(void*), void* argument)
{
    pthread_t thread;
    pthread_create(&thread, NULL, function, argument);
    pthread_join(thread, NULL);
    return thread;
}

int main(void)
{
    margen_window* window = open_page(false, false);
    margen_document* document = margen_window_document(window);
    margen_element* card = NULL;
    CHECK(margen_document_query_selector(document, margen_str_from_cstr(".card"), &card));
    required(card, "the card");

    /* A listener runs synchronously, inside the call that dispatches the event. */
    struct listener_state state = { 0 };
    margen_event_listener* listener = margen_event_listener_new(on_profile_viewed, &state, NULL);
    margen_event_target* target = margen_element_as_event_target(card);
    CHECK(margen_event_target_add_event_listener(target, margen_str_from_cstr("profile-viewed"), listener, NULL));
    dispatch(target);
    /* dispatch_event has returned, and the listener has already run. */
    expect_text("the listener ran inside dispatch_event, on the thread that dispatched", state.ran && pthread_equal(state.ran_on, pthread_self()) ? "true" : "false", "true");

    /* Another thread uses the same document. Nothing needs a lock. */
    on_another_thread(count_words, card);
    margen_string written;
    CHECK(margen_element_get_attribute(card, margen_str_from_cstr("data-words"), &written));
    expect("another thread counted the words in the heading and wrote them in", written, "2");

    /* Dispatched from another thread, the listener runs there. */
    pthread_t dispatcher = on_another_thread(dispatch, target);
    expect_text("a listener dispatched by another thread ran on that thread", pthread_equal(state.ran_on, dispatcher) ? "true" : "false", "true");

    char made[64] = "";
    on_another_thread(make_a_window, made);
    expect_text("a window made on another thread", made, "allowed");

    /* Many calls in a row: one hand-over for all of them. */
    if (!margen_run_on_document_thread(count_to_a_hundred, card))
        die("margen_run_on_document_thread");
    CHECK(margen_element_get_attribute(card, margen_str_from_cstr("data-count"), &written));
    expect("data-count after a batch of 100 updates", written, "100");

    /* A thread that must not wait for the engine, such as a garbage collector's, queues its releases instead. */
    on_another_thread(drop_a_reference, select_in(card, "h1"));
    char released[16];
    snprintf(released, sizeof released, "%zu", margen_drain_release_queue());
    expect_text("releases queued by a worker, run by a drain", released, "1");

    margen_event_listener_release(listener);
    margen_element_release(card);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
