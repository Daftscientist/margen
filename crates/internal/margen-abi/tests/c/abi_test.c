/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * The runtime tested from C, the way a C program uses it: through margen/abi.h and the test interface of
 * fixture.h. Built as strict C11 with warnings as errors (which also checks that the header is valid C), and
 * run by tests/c_abi.rs, which calls margen_abi_c_tests() and expects zero failures.
 */
#include "fixture.h"

#include <margen/abi.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            fprintf(stderr, "abi_test.c:%d: check failed: %s\n", __LINE__, #condition); \
            failures++; \
        } \
    } while (0)

/* True if an owned string holds exactly the NUL-terminated text `expected`. */
static int string_is(margen_string s, const char* expected)
{
    return s.data && s.len == strlen(expected) && memcmp(s.data, expected, s.len) == 0 && s.data[s.len] == 0;
}

static margen_test_object* new_object(const char* name)
{
    margen_test_object* object = NULL;
    CHECK(margen_test_object_new(margen_str_from_cstr(name), &object) == MARGEN_OK);
    CHECK(object != NULL);
    return object;
}

static void test_version(void)
{
    CHECK(margen_abi_version() == MARGEN_ABI_VERSION);
}

static void test_document_thread(void)
{
    CHECK(margen_init_document_thread());
    CHECK(margen_init_document_thread()); /* again from the same thread: still true */
    CHECK(margen_is_document_thread());
}

static void test_refcount(void)
{
    size_t live = margen_test_live_objects();
    margen_test_object* object = new_object("a");
    margen_test_root* root = margen_test_object_as_test_root(object);
    CHECK(margen_test_live_objects() == live + 1);
    CHECK(margen_test_root_ref_count(root) == 1);

    /* retain returns the same handle and adds a reference */
    CHECK(margen_test_object_retain(object) == object);
    CHECK(margen_test_root_ref_count(root) == 2);

    /* a getter's result is a new reference to the same object */
    margen_test_object* same = margen_test_object_self(object);
    CHECK(same == object);
    CHECK(margen_test_root_ref_count(root) == 3);

    /* every handle of one object is the root part's address, even where C++ puts it at an offset */
    CHECK(margen_test_object_handle_is_root_address(object));
    CHECK((void*)root == (void*)object);

    /* downcasts are checked and do not change the count */
    CHECK(margen_test_object_downcast(root) == object);
    CHECK(margen_test_root_ref_count(root) == 3);
    margen_test_root* plain = margen_test_root_new();
    CHECK(margen_test_object_downcast(plain) == NULL);
    margen_test_root_release(plain);

    /* any interface's release drops one reference; the last one destroys */
    margen_test_object_release(same);
    margen_test_root_release(root);
    CHECK(margen_test_root_ref_count(root) == 1);
    margen_test_object_release(object);
    CHECK(margen_test_live_objects() == live);

    /* NULL is allowed */
    CHECK(margen_test_object_retain(NULL) == NULL);
    margen_test_object_release(NULL);
}

static void test_strings(void)
{
    margen_test_object* object = new_object("caf\xc3\xa9");

    margen_string name = margen_test_object_name(object);
    CHECK(string_is(name, "caf\xc3\xa9"));
    margen_string_free(name);

    /* explicit length: bytes after len are not read, and no NUL is needed */
    margen_str slice = { "first-second-ignored", 12 };
    CHECK(margen_test_object_set_name(object, slice) == MARGEN_OK);
    name = margen_test_object_name(object);
    CHECK(string_is(name, "first-second"));

    /* a result passed straight back in */
    CHECK(margen_test_object_set_name(object, margen_string_view(name)) == MARGEN_OK);
    margen_string_free(name);

    /* invalid UTF-8 becomes U+FFFD */
    margen_str invalid = { "a\xff" "b", 3 };
    CHECK(margen_test_object_set_name(object, invalid) == MARGEN_OK);
    name = margen_test_object_name(object);
    CHECK(string_is(name, "a\xef\xbf\xbd" "b"));
    margen_string_free(name);

    /* null and empty are different */
    margen_string nickname = margen_test_object_nickname(object);
    CHECK(nickname.data == NULL && nickname.len == 0);
    margen_string_free(nickname); /* freeing null is allowed */
    margen_str empty = { "", 0 };
    CHECK(margen_test_object_set_nickname(object, empty) == MARGEN_OK);
    nickname = margen_test_object_nickname(object);
    CHECK(nickname.data != NULL && nickname.len == 0 && nickname.data[0] == 0);
    margen_string_free(nickname);
    CHECK(margen_test_object_set_nickname(object, margen_str_from_cstr(NULL)) == MARGEN_OK);
    nickname = margen_test_object_nickname(object);
    CHECK(nickname.data == NULL);

    /* arrays out, slices in */
    CHECK(margen_test_object_set_name(object, margen_str_from_cstr("x-y-z")) == MARGEN_OK);
    margen_string_array parts = { NULL, 0 };
    CHECK(margen_test_object_name_parts(object, &parts) == MARGEN_OK);
    CHECK(parts.len == 3);
    if (parts.len == 3) {
        CHECK(string_is(parts.items[0], "x"));
        CHECK(string_is(parts.items[1], "y"));
        CHECK(string_is(parts.items[2], "z"));
    }
    margen_string_array_free(parts);

    margen_str words[] = { { "one", 3 }, { "two", 3 } };
    margen_str_slice list = { words, 2 };
    margen_string joined = margen_test_join(list);
    CHECK(string_is(joined, "one-two"));
    margen_string_free(joined);
    margen_str_slice none = { NULL, 0 };
    joined = margen_test_join(none);
    CHECK(string_is(joined, ""));
    margen_string_free(joined);

    /* copied into the caller's memory and freed in one call; null and empty write nothing */
    CHECK(margen_test_object_set_name(object, margen_str_from_cstr("copied")) == MARGEN_OK);
    name = margen_test_object_name(object);
    char copy[8] = "-------";
    margen_string_copy_and_free(name, copy);
    CHECK(memcmp(copy, "copied-", 7) == 0);
    margen_string null_string = { NULL, 0 };
    margen_string_copy_and_free(null_string, copy);
    CHECK(memcmp(copy, "copied-", 7) == 0);

    margen_test_object_release(object);
}

static void test_errors(void)
{
    /* the status names and their reverse */
    CHECK(strcmp(margen_status_name(MARGEN_SYNTAX_ERR), "SyntaxError") == 0);
    CHECK(strcmp(margen_status_name(MARGEN_TYPE_ERROR), "TypeError") == 0);
    CHECK(margen_status_name(MARGEN_OK) == NULL);
    CHECK(margen_status_name(9999) == NULL);
    CHECK(margen_status_from_name(margen_str_from_cstr("HierarchyRequestError")) == MARGEN_HIERARCHY_REQUEST_ERR);
    CHECK(margen_status_from_name(margen_str_from_cstr("NoSuchError")) == MARGEN_UNKNOWN_ERROR);

    /* a failing constructor leaves its out parameter untouched */
    margen_test_object* object = (margen_test_object*)&failures;
    CHECK(margen_test_object_new(margen_str_from_cstr(""), &object) == MARGEN_SYNTAX_ERR);
    CHECK(object == (margen_test_object*)&failures);
    CHECK(margen_last_error_code() == MARGEN_SYNTAX_ERR);
    margen_string name = margen_last_error_name();
    margen_string message = margen_last_error_message();
    CHECK(string_is(name, "SyntaxError"));
    CHECK(string_is(message, "The name is empty."));
    margen_string_free(name);
    margen_string_free(message);

    /* a successful call keeps the last error; the next failure replaces it */
    object = new_object("ok");
    CHECK(margen_last_error_code() == MARGEN_SYNTAX_ERR);
    CHECK(margen_test_object_set_name(object, margen_str_from_cstr("has space")) == MARGEN_INVALID_CHARACTER_ERR);
    message = margen_last_error_message();
    CHECK(string_is(message, "The name contains whitespace."));
    margen_string_free(message);
    name = margen_test_object_name(object);
    CHECK(string_is(name, "ok")); /* the failed setter changed nothing */
    margen_string_free(name);

    /* code outside the engine can record errors the same way */
    CHECK(margen_set_last_error(MARGEN_RANGE_ERROR, margen_str_from_cstr("too far")) == MARGEN_RANGE_ERROR);
    name = margen_last_error_name();
    message = margen_last_error_message();
    CHECK(string_is(name, "RangeError"));
    CHECK(string_is(message, "too far"));
    margen_string_free(name);
    margen_string_free(message);

    margen_test_object_release(object);
}

/* Callback user data: counts calls and frees, and remembers the last value. */
struct counter {
    int calls;
    int frees;
    int32_t last_value;
    margen_test_object* last_object;
};

static void count_call(void* user_data, margen_test_object* object, int32_t value)
{
    struct counter* counter = (struct counter*)user_data;
    counter->calls++;
    counter->last_value = value;
    counter->last_object = object;
}

static void count_free(void* user_data)
{
    ((struct counter*)user_data)->frees++;
}

/* A callback that re-enters the engine: it replaces its own callback while running. */
static void replace_self(void* user_data, margen_test_object* object, int32_t value)
{
    struct counter* counter = (struct counter*)user_data;
    counter->calls++;
    counter->last_value = value;
    margen_test_object_clear_callback(object);
    CHECK(counter->frees == 0); /* still running, so not freed yet */
}

static void test_callbacks(void)
{
    margen_test_object* object = new_object("target");

    /* no callback yet: an error, not a crash */
    CHECK(margen_test_object_fire(object, 1) == MARGEN_NOT_FOUND_ERR);

    struct counter first = { 0, 0, 0, NULL };
    margen_test_callback callback = { count_call, &first, count_free };
    margen_test_object_set_callback(object, callback);
    CHECK(margen_test_object_fire(object, 7) == MARGEN_OK);
    CHECK(margen_test_object_fire(object, 8) == MARGEN_OK);
    CHECK(first.calls == 2 && first.last_value == 8);
    CHECK(first.last_object == object); /* the object argument is the same (borrowed) handle */
    CHECK(first.frees == 0);

    /* replacing the callback frees the old user data exactly once */
    struct counter second = { 0, 0, 0, NULL };
    margen_test_callback other = { count_call, &second, count_free };
    margen_test_object_set_callback(object, other);
    CHECK(first.frees == 1);
    CHECK(margen_test_object_fire(object, 3) == MARGEN_OK);
    CHECK(first.calls == 2 && second.calls == 1);

    /* a NULL free function is allowed */
    struct counter third = { 0, 0, 0, NULL };
    margen_test_callback no_free = { count_call, &third, NULL };
    margen_test_object_set_callback(object, no_free);
    CHECK(second.frees == 1);
    CHECK(margen_test_object_fire(object, 4) == MARGEN_OK);
    CHECK(third.calls == 1);

    /* re-entrancy: the callback clears itself; its user data is freed after it returns */
    struct counter fourth = { 0, 0, 0, NULL };
    margen_test_callback reentrant = { replace_self, &fourth, count_free };
    margen_test_object_set_callback(object, reentrant);
    CHECK(margen_test_object_fire(object, 5) == MARGEN_OK);
    CHECK(fourth.calls == 1 && fourth.frees == 1);
    CHECK(margen_test_object_fire(object, 6) == MARGEN_NOT_FOUND_ERR);

    /* destroying the object frees its callback's user data */
    struct counter fifth = { 0, 0, 0, NULL };
    margen_test_callback last = { count_call, &fifth, count_free };
    margen_test_object_set_callback(object, last);
    margen_test_object_release(object);
    CHECK(fifth.frees == 1 && fifth.calls == 0);
}

/* Releases a root through the untyped queue signature. */
static void release_root(void* handle)
{
    margen_test_root_release((margen_test_root*)handle);
}

static void test_release_queue_drain(void)
{
    size_t live = margen_test_live_objects();
    margen_test_object* object = new_object("queued");
    margen_test_object_release_later(object);
    margen_release_later(margen_test_root_new(), release_root);
    margen_test_object_release_later(NULL); /* ignored */
    CHECK(margen_test_live_objects() == live + 2); /* nothing is released until the queue is drained */
    CHECK(margen_drain_release_queue() == 2);
    CHECK(margen_test_live_objects() == live);
    CHECK(margen_drain_release_queue() == 0);
}

int margen_abi_c_tests(void)
{
    failures = 0;
    test_document_thread();
    test_version();
    test_refcount();
    test_strings();
    test_errors();
    test_callbacks();
    test_release_queue_drain();
    return failures;
}
