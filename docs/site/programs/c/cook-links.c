/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"

int main(void)
{
    margen_window* window = open_page("<a href=https://example.com/a>A</a> <a href=https://example.com/b>B</a>");
    margen_document* document = margen_window_document(window);
    margen_node_list* links = NULL;
    check(margen_document_query_selector_all(document, S("a[href]"), &links));

    for (uint32_t i = 0; i < margen_node_list_length(links); i++) {
        margen_node* node = NULL;
        check(margen_node_list_item(links, i, &node));
        /* A downcast is a view of the same reference: nothing extra to release. */
        print(margen_html_anchor_element_href(margen_html_anchor_element_downcast(margen_node_as_event_target(node))));
        margen_node_release(node);
    }

    margen_node_list_release(links);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
