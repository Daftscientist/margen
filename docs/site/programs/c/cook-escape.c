/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"

int main(int argc, char** argv)
{
    const char* unsafe = argc > 1 ? argv[1] : "5 < 6 & <script>";
    margen_window* window = open_page("<p></p>");
    margen_document* document = margen_window_document(window);
    margen_element* p = find(document, "p");

    /* As text, markup is only text. */
    check(margen_node_set_text_content(margen_element_as_node(p), S(unsafe)));
    print(margen_element_outer_html(p));

    margen_element_release(p);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
