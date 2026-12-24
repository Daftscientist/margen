/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"

int main(void)
{
    margen_window* window = open_page("<ul><li class=fruit>Lemon<li class=fruit>Plum<li>Bread</ul>");
    margen_document* document = margen_window_document(window);

    margen_element* first = find(document, ".fruit");
    print(margen_node_text_content(margen_element_as_node(first)));

    margen_node_list* all = NULL;
    check(margen_document_query_selector_all(document, S(".fruit"), &all));
    printf("%u fruit\n", margen_node_list_length(all));

    margen_element* table = find(document, "table");
    printf("%s\n", table ? "a table" : "no table");

    margen_node_list_release(all);
    margen_element_release(first);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
