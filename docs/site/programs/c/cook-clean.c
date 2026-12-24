/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"

int main(void)
{
    margen_window* window = open_page("<p>Nice <b>lemons</b><script>steal()</script></p><script>again()</script>");
    margen_document* document = margen_window_document(window);

    margen_element* script;
    while ((script = find(document, "script, style, iframe"))) {
        check(margen_element_remove(script));
        margen_element_release(script);
    }
    margen_element* body = find(document, "body");
    print(margen_element_inner_html(body));

    margen_element_release(body);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
