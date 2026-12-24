/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include <margen/margen.h>
#include <stdio.h>

int main(void)
{
    const char* html = "<h1>Hi</h1>";
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = margen_str_from_cstr(html);

    margen_window* window = NULL;
    if (margen_window_new(&init, &window) != MARGEN_OK)
        return 1;
    margen_document* document = margen_window_document(window);

    margen_element* title = NULL;
    if (margen_document_query_selector(document, margen_str_from_cstr("h1"), &title) != MARGEN_OK)
        return 1;
    margen_node_set_text_content(margen_element_as_node(title), margen_str_from_cstr("Hello from C"));

    margen_string result = margen_element_outer_html(title);
    printf("%s\n", result.data);

    margen_string_free(result);
    margen_element_release(title);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
