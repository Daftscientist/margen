// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// What the calls of bindings/bench.py --engine cost in C, which has no binding in between: the engine's own work, and the
// hand-over to its thread. The other languages' numbers are read against these. Prints one line per case:
//
//     engine c <direct|handed over> <case> <best> <median>        (nanoseconds per call)
//
// "Direct" runs the calls on the engine's thread, as Window.batch does; "handed over" on the program's own thread.

#include <margen/margen.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { ROUNDS = 9 };
static const double ROUND_SECONDS = 0.05;

static margen_document* document;
static margen_node* parent;
static margen_element* element;
static margen_event_target* target;
static margen_event* event;

static margen_str text(const char* value) { return (margen_str) { value, strlen(value) }; }

static void must(margen_status status)
{
    if (status) {
        fprintf(stderr, "a call failed with status %d\n", (int)status);
        exit(1);
    }
}

static void heard(void* data, margen_event* happened) { (void)data; (void)happened; }

static void read_number(void) { (void)margen_node_node_type((margen_node*)element); }
static void read_tag_name(void) { margen_string_free(margen_element_tag_name(element)); }

static void read_attribute(void)
{
    margen_string value;
    must(margen_element_get_attribute(element, text("class"), &value));
    margen_string_free(value);
}

static void set_attribute(void) { must(margen_element_set_attribute(element, text("title"), text("hello, world"))); }
static void read_child(void) { margen_node_release(margen_node_first_child(parent)); }

static void query(void)
{
    margen_element* found;
    must(margen_document_query_selector(document, text("#target"), &found));
    margen_element_release(found);
}

static void make_element(void)
{
    margen_element* made;
    must(margen_document_create_element(document, text("div"), NULL, &made));
    margen_element_release(made);
}

static void call_listener(void)
{
    bool result;
    must(margen_event_target_dispatch_event(target, event, &result));
}

static const struct {
    const char* name;
    void (*run)(void);
} cases[] = {
    { "read a number", read_number }, { "read a tag name", read_tag_name }, { "read an attribute", read_attribute },
    { "set an attribute", set_attribute }, { "read a child", read_child }, { "query", query },
    { "make an element", make_element }, { "call a listener", call_listener },
};

static double now(void)
{
    struct timespec time;
    clock_gettime(CLOCK_MONOTONIC, &time);
    return (double)time.tv_sec + (double)time.tv_nsec * 1e-9;
}

static double timed(void (*run)(void), long count)
{
    double started = now();
    for (long i = 0; i < count; i++)
        run();
    return now() - started;
}

static int ascending(const void* a, const void* b) { return (*(const double*)a > *(const double*)b) - (*(const double*)a < *(const double*)b); }

static void measure_all(void* where)
{
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        long count = 100;
        while (timed(cases[i].run, count) < ROUND_SECONDS / 2)
            count *= 2;
        double rounds[ROUNDS];
        for (int round = 0; round < ROUNDS; round++)
            rounds[round] = timed(cases[i].run, count) / (double)count * 1e9;
        qsort(rounds, ROUNDS, sizeof *rounds, ascending);
        printf("engine c %s %s %.0f %.0f\n", (const char*)where, cases[i].name, rounds[0], rounds[ROUNDS / 2]);
    }
}

int main(void)
{
    if (!margen_init())
        return 1;
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = text("<!doctype html><main><p id=target class='card wide'>text</p></main>");
    margen_window* window;
    must(margen_window_new(&init, &window));
    document = margen_window_document(window);
    must(margen_document_query_selector(document, text("#target"), &element));
    margen_element* main_element;
    must(margen_document_query_selector(document, text("main"), &main_element));
    parent = (margen_node*)main_element;
    margen_element* listening;
    must(margen_document_create_element(document, text("span"), NULL, &listening));
    target = (margen_event_target*)listening;
    margen_event_listener* listener = margen_event_listener_new(heard, NULL, NULL);
    must(margen_event_target_add_event_listener(target, text("ping"), listener, NULL));
    must(margen_event_new(text("ping"), NULL, &event));

    margen_run_on_document_thread(measure_all, "direct");
    measure_all("handed over");
    return 0;
}
