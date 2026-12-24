/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * The loader's C interface tested from C, the way a C host uses it: a hook that answers at once, one that answers
 * later, the controls (rules, private-address blocking, limits, cache, log), record and replay through bytes, and the
 * document loader. Built as strict C11 with warnings as errors, and run by tests/c_api.rs, which calls
 * margen_loader_c_tests() and expects no failed check.
 */
#include <margen/loader.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int margen_loader_c_tests(void);

static int failures;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            fprintf(stderr, "loader_test.c:%d: check failed: %s\n", __LINE__, #condition); \
            failures++; \
        } \
    } while (0)

static margen_str s(const char* text) { return margen_str_from_cstr(text); }
static const margen_str null_str = { NULL, 0 };

/* Copies text read by a copy function into a static buffer (enough for these tests). */
static char text_buffer[4096];
#define READ(call_with_destination) (text_buffer[(call_with_destination)] = 0, text_buffer)

/* A site: style.css, font.woff2 (cross-origin allowed) and a redirect; anything else is 404. Counts its calls. */
static int site_calls;

static void site(void* user_data, const margen_load_request* request, margen_load_reply* reply)
{
    char url[512];
    size_t length = margen_load_request_url(request, url, sizeof url - 1);
    url[length < sizeof url ? length : sizeof url - 1] = 0;
    (void)user_data;
    site_calls++;
    if (!strcmp(url, "https://example.com/style.css")) {
        margen_load_response* response = margen_load_response_new(200);
        margen_load_response_set_header(response, s("Content-Type"), s("text/css"));
        margen_load_response_set_body(response, (const uint8_t*)"p { color: green }", 18);
        margen_load_reply_send(reply, response);
    } else if (!strcmp(url, "https://example.com/broken")) {
        margen_load_reply_fail(reply, MARGEN_LOAD_ERROR_NETWORK, s("connection reset"));
    } else {
        margen_load_reply_send(reply, margen_load_response_new(404));
    }
}

static void test_requests_and_responses(void)
{
    margen_load_request* request = margen_load_request_new(s("https://example.com/a.woff2"), MARGEN_LOAD_KIND_FONT);
    margen_load_request_set_mode(request, MARGEN_LOAD_MODE_CORS);
    margen_load_request_set_header(request, s("Accept"), s("*/*"));
    margen_load_request_set_origin(request, s("https://example.org"));
    CHECK(!strcmp(READ(margen_load_request_url(request, text_buffer, sizeof text_buffer - 1)), "https://example.com/a.woff2"));
    CHECK(!strcmp(READ(margen_load_request_method(request, text_buffer, sizeof text_buffer - 1)), "GET"));
    CHECK(margen_load_request_kind(request) == MARGEN_LOAD_KIND_FONT);
    CHECK(margen_load_request_mode(request) == MARGEN_LOAD_MODE_CORS);
    CHECK(!strcmp(READ(margen_load_request_origin(request, text_buffer, sizeof text_buffer - 1)), "https://example.org"));
    CHECK(margen_load_request_header_count(request) == 1);
    CHECK(!strcmp(READ(margen_load_request_header(request, s("accept"), text_buffer, sizeof text_buffer - 1)), "*/*"));
    CHECK(margen_load_request_header(request, s("Origin"), NULL, 0) == MARGEN_LOAD_ABSENT);
    CHECK(margen_load_request_header_name(request, 1, NULL, 0) == MARGEN_LOAD_ABSENT);
    /* A destination too small gets the start; the full length comes back. */
    CHECK(margen_load_request_url(request, text_buffer, 5) == strlen("https://example.com/a.woff2"));
    CHECK(!memcmp(text_buffer, "https", 5));
    margen_load_request_free(request);

    margen_load_response* response = margen_load_response_new(200);
    margen_load_response_set_header(response, s("Content-Type"), s("font/woff2"));
    margen_load_response_set_body(response, (const uint8_t*)"\0\1\2", 3);
    CHECK(margen_load_response_status(response) == 200);
    CHECK(margen_load_response_body(response, NULL, 0) == 3);
    CHECK(!strcmp(READ(margen_load_response_header(response, s("content-type"), text_buffer, sizeof text_buffer - 1)), "font/woff2"));
    CHECK(margen_load_response_header_count(response) == 1);
    CHECK(!strcmp(READ(margen_load_response_header_name(response, 0, text_buffer, sizeof text_buffer - 1)), "Content-Type"));
    CHECK(!strcmp(READ(margen_load_response_header_value(response, 0, text_buffer, sizeof text_buffer - 1)), "font/woff2"));
    CHECK(margen_load_response_header_value(response, 1, NULL, 0) == MARGEN_LOAD_ABSENT);
    CHECK(!strcmp(READ(margen_load_response_status_text(response, text_buffer, sizeof text_buffer - 1)), "OK"));
    margen_load_response_set_status_text(response, s("Fine"));
    CHECK(!strcmp(READ(margen_load_response_status_text(response, text_buffer, sizeof text_buffer - 1)), "Fine"));
    margen_load_response_free(response);
}

static void test_fetch_through_a_hook(void)
{
    margen_load_hook* hook = margen_load_hook_new(site, NULL, NULL);
    margen_load_request* request = margen_load_request_new(s("https://example.com/style.css"), MARGEN_LOAD_KIND_STYLE);
    margen_load_outcome* outcome = margen_load_fetch(hook, request);
    CHECK(margen_load_outcome_ok(outcome));
    const margen_load_response* response = margen_load_outcome_response(outcome);
    CHECK(response && margen_load_response_status(response) == 200);
    CHECK(response && !strcmp(READ(margen_load_response_body(response, (uint8_t*)text_buffer, sizeof text_buffer - 1)), "p { color: green }"));
    margen_load_outcome_free(outcome);
    margen_load_request_free(request);

    request = margen_load_request_new(s("https://example.com/broken"), MARGEN_LOAD_KIND_STYLE);
    outcome = margen_load_fetch(hook, request);
    CHECK(!margen_load_outcome_ok(outcome));
    CHECK(margen_load_outcome_response(outcome) == NULL);
    CHECK(margen_load_outcome_error_kind(outcome) == MARGEN_LOAD_ERROR_NETWORK);
    CHECK(!strcmp(READ(margen_load_outcome_error_message(outcome, text_buffer, sizeof text_buffer - 1)), "connection reset"));
    margen_load_outcome_free(outcome);
    margen_load_request_free(request);
    margen_load_hook_release(hook);
}

/* A hook that keeps its replies, to answer them later (as a host with its own event loop does). */
static margen_load_reply* kept[8];
static int kept_count;
static int freed_user_data;

static void keeper(void* user_data, const margen_load_request* request, margen_load_reply* reply)
{
    (void)user_data;
    (void)request;
    kept[kept_count++] = reply;
}

static void free_keeper(void* user_data)
{
    CHECK(user_data == (void*)&kept_count);
    freed_user_data++;
}

/* The document loader's callback: records each outcome's status, or 1000 + the error kind. */
static int outcomes[8];
static int outcome_count;

static void done(void* context, const margen_load_outcome* outcome)
{
    CHECK(context == (void*)outcomes);
    const margen_load_response* response = margen_load_outcome_response(outcome);
    outcomes[outcome_count++] = response ? margen_load_response_status(response) : 1000 + (int)margen_load_outcome_error_kind(outcome);
}

static void test_loader_applies_late_answers_when_polled(void)
{
    margen_load_hook* hook = margen_load_hook_new(keeper, &kept_count, free_keeper);
    margen_loader* loader = margen_loader_new(hook);
    margen_load_hook_release(hook);
    margen_load_request* request = margen_load_request_new(s("https://example.com/a.png"), MARGEN_LOAD_KIND_IMAGE);
    margen_loader_start(loader, request, done, outcomes);
    uint64_t second = margen_loader_start(loader, request, done, outcomes);
    margen_loader_start(loader, request, done, outcomes);
    margen_load_request_free(request);
    CHECK(kept_count == 3);
    CHECK(margen_loader_pending(loader) == 3);
    CHECK(margen_loader_poll(loader) == 0);

    margen_load_reply_send(kept[0], margen_load_response_new(200));
    CHECK(outcome_count == 0); /* applied at the next poll, not inside send */
    CHECK(margen_loader_poll(loader) == 1);
    CHECK(outcome_count == 1 && outcomes[0] == 200);

    CHECK(margen_loader_cancel(loader, second));
    CHECK(!margen_loader_cancel(loader, second));
    CHECK(outcome_count == 2 && outcomes[1] == 1000 + MARGEN_LOAD_ERROR_CANCELLED);
    margen_load_reply_drop(kept[1]); /* the cancelled request's reply: nobody waits for it */

    /* Released with one request waiting: it ends as cancelled, and the hook's user data is freed. */
    margen_loader_release(loader);
    CHECK(outcome_count == 3 && outcomes[2] == 1000 + MARGEN_LOAD_ERROR_CANCELLED);
    margen_load_reply_send(kept[2], margen_load_response_new(200)); /* too late: nobody waits */
    CHECK(outcome_count == 3);
    CHECK(freed_user_data == 1);
}

static void test_loader_without_a_hook_refuses(void)
{
    margen_loader* loader = margen_loader_new(NULL);
    margen_load_request* request = margen_load_request_new(s("https://example.com/a.css"), MARGEN_LOAD_KIND_STYLE);
    outcome_count = 0;
    margen_loader_start(loader, request, done, outcomes);
    CHECK(margen_loader_wait(loader, UINT64_MAX));
    CHECK(outcome_count == 1 && outcomes[0] == 1000 + MARGEN_LOAD_ERROR_REFUSED);
    margen_load_request_free(request);
    margen_loader_release(loader);
}

static margen_load_outcome* fetch(margen_load_hook* hook, const char* url, margen_load_kind kind)
{
    margen_load_request* request = margen_load_request_new(s(url), kind);
    margen_load_outcome* outcome = margen_load_fetch(hook, request);
    margen_load_request_free(request);
    return outcome;
}

static margen_load_error_kind fetch_error(margen_load_hook* hook, const char* url, margen_load_kind kind)
{
    margen_load_outcome* outcome = fetch(hook, url, kind);
    margen_load_error_kind kind_of_error = margen_load_outcome_ok(outcome) ? (margen_load_error_kind)-1 : margen_load_outcome_error_kind(outcome);
    margen_load_outcome_free(outcome);
    return kind_of_error;
}

static void test_controls(void)
{
    margen_load_hook* inner = margen_load_hook_new(site, NULL, NULL);
    margen_load_cache* cache = margen_load_cache_new(0);
    margen_load_controls* controls = margen_load_controls_new(inner);
    CHECK(margen_load_controls_allow(controls, s("https"), null_str, null_str, -1) == MARGEN_OK);
    CHECK(margen_load_controls_deny(controls, null_str, null_str, null_str, MARGEN_LOAD_KIND_OBJECT) == MARGEN_OK);
    CHECK(margen_load_controls_limit(controls, MARGEN_LOAD_LIMIT_REQUESTS, 6) == MARGEN_OK);
    CHECK(margen_load_controls_limit(controls, (margen_load_limit)99, 1) == MARGEN_TYPE_ERROR);
    CHECK(margen_load_controls_cache(controls, cache) == MARGEN_OK);
    CHECK(margen_load_controls_header(controls, s("User-Agent"), s("C test")) == MARGEN_OK);
    margen_load_hook* hook = margen_load_controls_hook(controls);
    CHECK(margen_load_controls_allow_private_addresses(controls, true) == MARGEN_INVALID_STATE_ERR);

    site_calls = 0;
    CHECK(fetch_error(hook, "https://example.com/style.css", MARGEN_LOAD_KIND_STYLE) == (margen_load_error_kind)-1);
    CHECK(fetch_error(hook, "https://example.com/style.css", MARGEN_LOAD_KIND_STYLE) == (margen_load_error_kind)-1);
    CHECK(site_calls == 1); /* the second came from the cache */
    CHECK(margen_load_cache_count(cache) == 1);
    CHECK(fetch_error(hook, "http://example.com/style.css", MARGEN_LOAD_KIND_STYLE) == MARGEN_LOAD_ERROR_REFUSED);
    CHECK(fetch_error(hook, "https://example.com/movie", MARGEN_LOAD_KIND_OBJECT) == MARGEN_LOAD_ERROR_REFUSED);
    CHECK(fetch_error(hook, "https://169.254.169.254/latest", MARGEN_LOAD_KIND_OTHER) == MARGEN_LOAD_ERROR_REFUSED);
    CHECK(fetch_error(hook, "https://example.com/x", MARGEN_LOAD_KIND_OTHER) == (margen_load_error_kind)-1); /* 404 */
    CHECK(fetch_error(hook, "https://example.com/y", MARGEN_LOAD_KIND_OTHER) == MARGEN_LOAD_ERROR_LIMIT_EXCEEDED);
    CHECK(margen_load_controls_request_count(controls) == 7);

    CHECK(margen_load_controls_log_count(controls) == 7);
    CHECK(!strcmp(READ(margen_load_controls_log_url(controls, 0, text_buffer, sizeof text_buffer - 1)), "https://example.com/style.css"));
    CHECK(margen_load_controls_log_loaded(controls, 0) && !margen_load_controls_log_from_cache(controls, 0));
    CHECK(margen_load_controls_log_status(controls, 0) == 200 && margen_load_controls_log_bytes(controls, 0) == 18);
    CHECK(margen_load_controls_log_from_cache(controls, 1));
    CHECK(!margen_load_controls_log_loaded(controls, 4));
    CHECK(margen_load_controls_log_error_kind(controls, 4) == MARGEN_LOAD_ERROR_REFUSED);
    CHECK(strstr(READ(margen_load_controls_log_message(controls, 4, text_buffer, sizeof text_buffer - 1)), "169.254.169.254") != NULL);
    CHECK(margen_load_controls_log_kind(controls, 3) == MARGEN_LOAD_KIND_OBJECT);
    CHECK(margen_load_controls_log_url(controls, 7, NULL, 0) == MARGEN_LOAD_ABSENT);

    margen_load_hook_release(hook);
    margen_load_controls_release(controls);
    margen_load_cache_release(cache);
    margen_load_hook_release(inner);
}

static void test_record_and_replay(void)
{
    margen_load_hook* inner = margen_load_hook_new(site, NULL, NULL);
    margen_load_recording* recording = margen_load_recording_new();
    margen_load_controls* controls = margen_load_controls_new(inner);
    CHECK(margen_load_controls_record(controls, recording) == MARGEN_OK);
    margen_load_hook* hook = margen_load_controls_hook(controls);
    margen_load_outcome_free(fetch(hook, "https://example.com/style.css", MARGEN_LOAD_KIND_STYLE));
    margen_load_outcome_free(fetch(hook, "https://example.com/broken", MARGEN_LOAD_KIND_STYLE));
    CHECK(margen_load_recording_count(recording) == 2);

    size_t length = margen_load_recording_save(recording, NULL, 0);
    uint8_t* bytes = malloc(length);
    CHECK(margen_load_recording_save(recording, bytes, length) == length);
    margen_load_recording* restored = NULL;
    CHECK(margen_load_recording_load(bytes, length, &restored) == MARGEN_OK);
    margen_load_recording* bad = NULL;
    CHECK(margen_load_recording_load(bytes, length - 1, &bad) == MARGEN_DATA_ERROR && bad == NULL);
    free(bytes);

    margen_load_hook* replay = margen_load_recording_replay(restored);
    site_calls = 0;
    margen_load_outcome* outcome = fetch(replay, "https://example.com/style.css", MARGEN_LOAD_KIND_STYLE);
    CHECK(margen_load_outcome_ok(outcome));
    CHECK(!strcmp(READ(margen_load_response_body(margen_load_outcome_response(outcome), (uint8_t*)text_buffer, sizeof text_buffer - 1)), "p { color: green }"));
    margen_load_outcome_free(outcome);
    CHECK(fetch_error(replay, "https://example.com/broken", MARGEN_LOAD_KIND_STYLE) == MARGEN_LOAD_ERROR_NETWORK);
    CHECK(fetch_error(replay, "https://example.com/new", MARGEN_LOAD_KIND_STYLE) == MARGEN_LOAD_ERROR_NOT_FOUND);
    CHECK(site_calls == 0);

    margen_load_hook_release(replay);
    margen_load_recording_release(restored);
    margen_load_hook_release(hook);
    margen_load_controls_release(controls);
    margen_load_recording_release(recording);
    margen_load_hook_release(inner);
}

/* A hook that answers every request three times, each time in another way. */
static void eager(void* user_data, const margen_load_request* request, margen_load_reply* reply)
{
    (void)user_data;
    (void)request;
    margen_load_reply_send(reply, margen_load_response_new(204));
    margen_load_reply_send(reply, margen_load_response_new(500));
    margen_load_reply_fail(reply, MARGEN_LOAD_ERROR_NETWORK, s("again"));
    margen_load_reply_drop(reply);
}

static void test_only_the_first_answer_counts(void)
{
    margen_load_hook* hook = margen_load_hook_new(eager, NULL, NULL);
    margen_load_outcome* outcome = fetch(hook, "https://example.com/style.css", MARGEN_LOAD_KIND_STYLE);
    CHECK(margen_load_outcome_ok(outcome));
    CHECK(margen_load_response_status(margen_load_outcome_response(outcome)) == 204);
    margen_load_outcome_free(outcome);
    margen_load_hook_release(hook);
}

int margen_loader_c_tests(void)
{
    failures = 0;
    test_requests_and_responses();
    test_fetch_through_a_hook();
    test_loader_applies_late_answers_when_polled();
    test_loader_without_a_hook_refuses();
    test_controls();
    test_record_and_replay();
    test_only_the_first_answer_counts();
    return failures;
}
