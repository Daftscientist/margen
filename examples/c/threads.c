/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * The thread rules: one thread owns the document, and other threads get plain data.
 *
 * The thread that creates the first window is the document thread. The library does no locking, so every call on every
 * object of that document is made there, and the library calls your listeners there too, from inside your own call.
 * Other threads cannot make a window, and what they work on is plain values (strings, numbers) that the document
 * thread hands them and takes back. margen_is_document_thread() tells which kind of thread you are on.
 *
 * Build and run: sh examples/c/run.sh LIBRARY
 */
#include "common.h"

#include <pthread.h>

/* What the listener leaves behind for main to read; the listener's user data. */
struct listener_state {
    int ran;
    int on_document_thread;
};

/* A listener: the library calls it on the document thread, inside margen_event_target_dispatch_event. */
static void on_profile_viewed(void* user_data, margen_event* event)
{
    struct listener_state* state = user_data;
    (void)event;
    state->ran = 1;
    state->on_document_thread = margen_is_document_thread();
}

/* Another thread tries to make a window. It is refused, and the error is this thread's own last error. */
static void* make_a_window(void* result)
{
    margen_window* window = NULL;
    margen_status status = margen_window_new(NULL, &window);
    margen_string name = margen_last_error_name();
    snprintf(result, 64, "%.*s", (int)name.len, name.data);
    margen_string_free(name);
    if (status == MARGEN_OK)
        snprintf(result, 64, "allowed");
    return NULL;
}

/* A worker: plain data in, plain data out. It never touches the library. */
struct count_job {
    char text[128];
    int words;
};

static void* count_words(void* argument)
{
    struct count_job* job = argument;
    int in_word = 0;
    job->words = 0;
    for (const char* c = job->text; *c; c++) {
        int space = *c == ' ' || *c == '\n' || *c == '\t';
        if (!space && !in_word)
            job->words++;
        in_word = !space;
    }
    return NULL;
}

/* A worker drops a reference it was given. Releasing is the one thing it may do with that object: margen_<interface>_release_later
   queues the release, and the document thread runs the queue. */
static void* drop_a_reference(void* handle)
{
    margen_element_release_later(handle);
    return NULL;
}

int main(void)
{
    /* This thread makes the first window, so it is the document thread from here on. */
    margen_window* window = open_page(false, false);
    margen_document* document = margen_window_document(window);
    margen_element* card = NULL;
    CHECK(margen_document_query_selector(document, margen_str_from_cstr(".card"), &card));
    required(card, "the card");

    /* A listener runs on the document thread, synchronously, inside the call that dispatches the event. */
    struct listener_state state = { 0, 0 };
    margen_event_listener* listener = margen_event_listener_new(on_profile_viewed, &state, NULL);
    margen_event_target* target = margen_element_as_event_target(card);
    CHECK(margen_event_target_add_event_listener(target, margen_str_from_cstr("profile-viewed"), listener, NULL));
    margen_event* event = NULL;
    CHECK(margen_event_new(margen_str_from_cstr("profile-viewed"), NULL, &event));
    bool not_canceled;
    CHECK(margen_event_target_dispatch_event(target, event, &not_canceled));
    /* dispatch_event has returned, and the listener has already run. */
    expect_text("the listener ran inside dispatch_event, on the document thread", state.ran && state.on_document_thread ? "true" : "false", "true");

    /* Another thread cannot make a window: the library belongs to this one. */
    char refused[64] = "";
    pthread_t thread;
    pthread_create(&thread, NULL, make_a_window, refused);
    pthread_join(thread, NULL);
    expect_text("a window made on another thread", refused, "InvalidStateError");

    /* What a worker can do: take a plain value, work on it, and hand a plain value back. The document thread reads
       the text out, the worker counts, and the document thread writes the result in. */
    margen_element* heading = select_in(card, "h1");
    margen_string text = margen_node_text_content(margen_element_as_node(heading));
    struct count_job job = { "", 0 };
    snprintf(job.text, sizeof job.text, "%.*s", (int)text.len, text.data);
    margen_string_free(text);
    pthread_create(&thread, NULL, count_words, &job);
    pthread_join(thread, NULL);
    char words[16];
    snprintf(words, sizeof words, "%d", job.words);
    expect_text("a worker counted the words in the heading", words, "2");
    CHECK(margen_element_set_attribute(card, margen_str_from_cstr("data-words"), margen_str_from_cstr(words)));
    margen_string written;
    CHECK(margen_element_get_attribute(card, margen_str_from_cstr("data-words"), &written));
    expect("data-words, written on the document thread", written, "2");

    /* The one exception to "every call on the document thread": give a worker its own reference, and let it drop it with
       release_later. Nothing is released until this thread runs the queue, which says how many releases it ran. */
    margen_element* handed_over = select_in(card, "h1");
    pthread_create(&thread, NULL, drop_a_reference, handed_over);
    pthread_join(thread, NULL);
    char released[16];
    snprintf(released, sizeof released, "%zu", margen_drain_release_queue());
    expect_text("releases queued by a worker, run on the document thread", released, "1");

    margen_element_release(heading);
    margen_event_release(event);
    margen_event_listener_release(listener);
    margen_element_release(card);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
