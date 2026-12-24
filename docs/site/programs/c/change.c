/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"

int main(void)
{
    margen_window* window = open_page("<ul><li>Lemon</li></ul>");
    margen_document* document = margen_window_document(window);
    margen_element* list = find(document, "ul");
    margen_element* lemon = find(document, "li");

    margen_element* plum = NULL;
    check(margen_document_create_element(document, S("li"), NULL, &plum));
    check(margen_node_set_text_content(margen_element_as_node(plum), S("Plum")));
    check(margen_element_set_attribute(plum, S("data-price"), S("0.30")));

    margen_node* added = NULL;
    check(margen_node_append_child(margen_element_as_node(list), margen_element_as_node(plum), &added));

    margen_string price = { NULL, 0 };
    check(margen_element_get_attribute(plum, S("data-price"), &price));
    print(price);

    check(margen_element_remove(lemon));
    print(margen_element_outer_html(list));

    margen_node_release(added);
    margen_element_release(plum);
    margen_element_release(lemon);
    margen_element_release(list);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
