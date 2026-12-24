/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * Handle errors.
 *
 * A function that can fail returns a margen_status, and MARGEN_OK is 0. After a failure, the error is described by
 * margen_last_error_name() (the web's name, "SyntaxError"), margen_last_error_message() and margen_last_error_code(),
 * for this thread, until the next failure. Nothing that is merely absent is an error: a selector that matches nothing
 * gives MARGEN_OK and a NULL result, as querySelector gives null.
 *
 * Build and run: sh examples/c/run.sh LIBRARY
 */
#include "common.h"

/* Checks that a call failed, and that the web's name for the failure is the expected one. */
static void expect_error(const char* label, margen_status status, const char* expected_name)
{
    if (status == MARGEN_OK) {
        fprintf(stderr, "%s: the call was expected to fail\n", label);
        exit(1);
    }
    expect(label, margen_last_error_name(), expected_name);
}

int main(void)
{
    margen_window* window = open_page(false, false); /* no engines: no computed styles */
    margen_document* document = margen_window_document(window);
    margen_element* card = NULL;
    CHECK(margen_document_query_selector(document, margen_str_from_cstr(".card"), &card));
    required(card, "the card");
    margen_element* heading = select_in(card, "h1");

    /* Absent is not an error. */
    margen_element* missing = NULL;
    CHECK(margen_document_query_selector(document, margen_str_from_cstr(".missing"), &missing));
    expect_text("query_selector(\".missing\")", missing ? "found" : "no match, no error", "no match, no error");

    /* These are errors, each with the name a browser gives it. On failure the result is not set. */
    margen_element* element = NULL;
    expect_error("query_selector(\"!!\")", margen_document_query_selector(document, margen_str_from_cstr("!!"), &element), "SyntaxError");
    expect_error("create_element(\"not a name\")", margen_document_create_element(document, margen_str_from_cstr("not a name"), NULL, &element), "InvalidCharacterError");
    margen_node* node = NULL;
    expect_error("appending the card to its own heading", margen_node_append_child(margen_element_as_node(heading), margen_element_as_node(card), &node), "HierarchyRequestError");

    /* The window's engines are checked too. This window runs none, so it has no computed styles; the error names what to add. */
    margen_css_style_declaration* style = NULL;
    margen_str no_pseudo_element = { NULL, 0 };
    expect_error("get_computed_style without the Style engine", margen_window_get_computed_style(window, card, no_pseudo_element, &style), "NotSupportedError");
    margen_string message = margen_last_error_message();
    printf("  the message says: %.*s\n", (int)message.len, message.data);
    if (!strstr(message.data, "MARGEN_ENGINE_STYLE"))
        die("the message names the engine to add");
    margen_string_free(message);

    /* A setting the window refuses is refused when it is made, with the error of the web for it. */
    margen_window_init init;
    margen_window* refused = NULL;
    margen_window_init_default(&init);
    init.color_scheme = margen_str_from_cstr("sepia");
    expect_error("a colour scheme of \"sepia\"", margen_window_new(&init, &refused), "TypeError");
    /* Layout works from computed styles, so a window that lists it must list Style too. */
    const margen_engine engines[] = { MARGEN_ENGINE_LAYOUT };
    margen_window_init_default(&init);
    init.engines = engines;
    init.engine_count = 1;
    expect_error("the Layout engine without the Style engine", margen_window_new(&init, &refused), "NotSupportedError");

    margen_element_release(heading);
    margen_element_release(card);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
