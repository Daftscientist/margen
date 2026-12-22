/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"

/* Your own source of files: a folder, a cache, an HTTP client. */
static size_t fetch(const char* name, char* text, size_t size)
{
    FILE* file = fopen(name, "rb");
    size_t length = file ? fread(text, 1, size, file) : 0;
    if (file)
        fclose(file);
    return length;
}

int main(void)
{
    margen_window* window = open_page("<link rel=stylesheet href=theme.css><h1>Hello</h1>");
    margen_document* document = margen_window_document(window);
    margen_element* link = find(document, "link[rel=stylesheet]");

    margen_string href;
    check(margen_element_get_attribute(link, S("href"), &href));
    char css[1024];
    size_t length = fetch(href.data, css, sizeof css);
    margen_string_free(href);

    margen_element* style = NULL;
    check(margen_document_create_element(document, S("style"), NULL, &style));
    check(margen_node_set_text_content(margen_element_as_node(style), (margen_str) { css, length }));
    margen_node* parent = margen_node_parent_node(margen_element_as_node(link));
    margen_node* old = NULL;
    check(margen_node_replace_child(parent, margen_element_as_node(style), margen_element_as_node(link), &old));

    margen_element* title = find(document, "h1");
    margen_css_style_declaration* computed = NULL;
    margen_string color;
    check(margen_window_get_computed_style(window, title, S(NULL), &computed));
    check(margen_css_style_declaration_get_property_value(computed, S("color"), &color));
    print(color);

    margen_css_style_declaration_release(computed);
    margen_element_release(title);
    margen_node_release(old);
    margen_node_release(parent);
    margen_element_release(style);
    margen_element_release(link);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
