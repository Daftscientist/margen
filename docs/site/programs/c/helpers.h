/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

/* Five small helpers that keep C programs short. Copy them into yours. */
#ifndef HELPERS_H
#define HELPERS_H

#include <margen/margen.h>
#include <stdio.h>
#include <stdlib.h>

/* A C string as a function argument. */
#define S(text) margen_str_from_cstr(text)

/* Stops the program when a call fails, and says why. */
static inline void check(margen_status status)
{
    if (status == MARGEN_OK)
        return;
    margen_string message = margen_last_error_message();
    fprintf(stderr, "%s\n", message.data);
    margen_string_free(message);
    exit(1);
}

/* Prints a string the library gave you, then frees it. */
static inline void print(margen_string text)
{
    printf("%s\n", text.data ? text.data : "(null)");
    margen_string_free(text);
}

/* Opens a page with the style engine on. Release the window when you are done. */
static inline margen_window* open_page(const char* html)
{
    static const margen_engine engines[] = { MARGEN_ENGINE_STYLE };
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = S(html);
    init.engines = engines;
    init.engine_count = 1;

    margen_window* window = NULL;
    check(margen_window_new(&init, &window));
    return window;
}

/* The first element that matches, or NULL. Release it when you are done. */
static inline margen_element* find(margen_document* document, const char* selector)
{
    margen_element* found = NULL;
    check(margen_document_query_selector(document, S(selector), &found));
    return found;
}

#endif
