/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * What the C examples share: the page they all read, and the little functions that check what they print.
 * None of it is Margen's API; the examples are the part to copy.
 */
#ifndef MARGEN_EXAMPLES_COMMON_H
#define MARGEN_EXAMPLES_COMMON_H

#include <margen/margen.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The page every example reads. Nothing is fetched: the style sheet is inside the page. */
static const char PAGE[] =
    "<!doctype html>\n"
    "<title>Ada Lovelace</title>\n"
    "<style>\n"
    "  .card { color: rebeccapurple; width: 50vw }\n"
    "  .card.active { color: tomato }\n"
    "  @media (prefers-color-scheme: dark) { .card { color: white } }\n"
    "  h1 { font-size: 2em; margin-left: 1em }\n"
    "  a { color: inherit }\n"
    "</style>\n"
    "<article class=\"card\" id=\"profile\">\n"
    "  <h1>Ada Lovelace</h1>\n"
    "  <p>Mathematician and <em>first programmer</em>.</p>\n"
    "  <a href=\"ada\">Profile</a>\n"
    "</article>";

/* Every function of the library that can fail returns a margen_status. CHECK stops the program on a failure. */
#define CHECK(call) \
    do { \
        if ((call) != MARGEN_OK) \
            die(#call); \
    } while (0)

/* Stops the program with the library's own description of the failure: the last error of this thread. */
static inline void die(const char* call)
{
    margen_string name = margen_last_error_name();
    margen_string message = margen_last_error_message();
    fprintf(stderr, "%s failed: %.*s: %.*s\n", call, (int)name.len, name.data, (int)message.len, message.data);
    exit(1);
}

/* An element a query gave, which is NULL when nothing matched; stops the program for an element the page must have. */
static inline margen_element* required(margen_element* element, const char* what)
{
    if (!element) {
        fprintf(stderr, "%s is not in the document\n", what);
        exit(1);
    }
    return element;
}

/* Prints "label: actual" and stops the program if it is not what the example says it should be. */
static inline void expect_text(const char* label, const char* actual, const char* expected)
{
    printf("%s: %s\n", label, actual);
    if (strcmp(actual, expected) != 0) {
        fprintf(stderr, "%s: expected \"%s\"\n", label, expected);
        exit(1);
    }
}

/* The same for a string the library gave: it is checked, then freed. A null string reads as "". */
static inline void expect(const char* label, margen_string actual, const char* expected)
{
    char* copy = malloc(actual.len + 1);
    if (actual.len)
        memcpy(copy, actual.data, actual.len);
    copy[actual.len] = '\0';
    margen_string_free(actual);
    expect_text(label, copy, expected);
    free(copy);
}

/* A window on the page. `dark` asks for the dark colour scheme, and `with_style` for the style engine. */
static inline margen_window* open_page(bool dark, bool with_style)
{
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = margen_str_from_cstr(PAGE);
    init.base_url = margen_str_from_cstr("https://example.com/users/");
    init.width = 800;
    init.height = 600;
    if (dark)
        init.color_scheme = margen_str_from_cstr("dark");
    static const margen_engine engines[] = { MARGEN_ENGINE_STYLE };
    if (with_style) {
        init.engines = engines;
        init.engine_count = 1;
    }
    margen_window* window = NULL;
    CHECK(margen_window_new(&init, &window));
    return window;
}

/* The window's computed style of an element: a CSSStyleDeclaration, which you release. */
static inline margen_css_style_declaration* computed_style(margen_window* window, margen_element* element)
{
    margen_css_style_declaration* style = NULL;
    margen_str no_pseudo_element = { NULL, 0 };
    CHECK(margen_window_get_computed_style(window, element, no_pseudo_element, &style));
    return style;
}

/* An element's first match for a selector; stops the program if there is none. */
static inline margen_element* select_in(margen_element* parent, const char* selector)
{
    margen_element* found = NULL;
    CHECK(margen_element_query_selector(parent, margen_str_from_cstr(selector), &found));
    return required(found, selector);
}

/* The text of an element and everything inside it, checked against what is expected. */
static inline void expect_text_content(const char* label, margen_element* element, const char* expected)
{
    expect(label, margen_node_text_content(margen_element_as_node(element)), expected);
}

/* The computed value of one property, checked against what is expected. */
static inline void expect_style(const char* label, margen_css_style_declaration* style, const char* property, const char* expected)
{
    margen_string value;
    CHECK(margen_css_style_declaration_get_property_value(style, margen_str_from_cstr(property), &value));
    expect(label, value, expected);
}

/* The tag names of an element's children, as "H1, P, A". */
static inline void child_tags(margen_element* parent, char* out, size_t capacity)
{
    margen_html_collection* children = margen_element_children(parent);
    size_t used = 0;
    out[0] = '\0';
    for (uint32_t index = 0; index < margen_html_collection_length(children); index++) {
        margen_element* child = NULL;
        CHECK(margen_html_collection_item(children, index, &child));
        margen_string tag = margen_element_tag_name(child);
        used += (size_t)snprintf(out + used, capacity - used, "%s%.*s", index ? ", " : "", (int)tag.len, tag.data);
        margen_string_free(tag);
        margen_element_release(child);
    }
    margen_html_collection_release(children);
}

#endif
