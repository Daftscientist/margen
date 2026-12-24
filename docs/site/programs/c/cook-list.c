/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"

int main(void)
{
    const char* names[] = { "Lemon", "Plum", "Orange" };
    margen_window* window = open_page("<ul></ul>");
    margen_document* document = margen_window_document(window);
    margen_element* list = find(document, "ul");

    for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
        margen_element* item = NULL;
        margen_node* added = NULL;
        check(margen_document_create_element(document, S("li"), NULL, &item));
        check(margen_node_set_text_content(margen_element_as_node(item), S(names[i])));
        check(margen_node_append_child(margen_element_as_node(list), margen_element_as_node(item), &added));
        margen_node_release(added);
        margen_element_release(item);
    }
    print(margen_element_outer_html(list));

    margen_element_release(list);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
