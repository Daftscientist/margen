/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"

/* Prints an element and everything in it, then releases it. */
static void outline(margen_element* element, int depth)
{
    margen_string name = margen_element_local_name(element);
    printf("%*s%s\n", depth * 2, "", name.data);
    margen_string_free(name);

    margen_element* child = margen_element_first_element_child(element);
    while (child) {
        margen_element* next = margen_element_next_element_sibling(child);
        outline(child, depth + 1);
        child = next;
    }
    margen_element_release(element);
}

int main(void)
{
    margen_window* window = open_page("<article><h1>Lemons</h1><p>Fresh, <b>today</b>.</p></article>");
    margen_document* document = margen_window_document(window);
    outline(find(document, "article"), 0);

    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
