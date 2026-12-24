/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"

int main(void)
{
    margen_window* window = open_page("<p class=fruit>Lemon</p>");
    margen_document* document = margen_window_document(window);
    margen_element* lemon = find(document, "p");
    margen_dom_token_list* classes = margen_element_class_list(lemon);

    /* Several classes at once: an array, and how many it holds. */
    margen_str names[] = { S("fresh"), S("yellow") };
    check(margen_dom_token_list_add(classes, (margen_str_slice) { names, 2 }));

    print(margen_dom_token_list_value(classes));

    bool fresh = false;
    check(margen_dom_token_list_contains(classes, S("fresh"), &fresh));
    printf("%s\n", fresh ? "fresh" : "not fresh");

    margen_dom_token_list_release(classes);
    margen_element_release(lemon);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
