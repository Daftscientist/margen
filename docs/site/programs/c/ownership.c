/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"

int main(void)
{
    margen_window* window = open_page("<h1 id=top>Lemons</h1>");
    margen_document* document = margen_window_document(window);
    margen_element* title = find(document, "h1");

    /* The title keeps what it needs alive, so these can go first. */
    margen_document_release(document);
    margen_window_release(window);

    /* A second reference needs a second release. */
    margen_element* again = margen_element_retain(title);
    margen_element_release(title);
    print(margen_element_id(again));
    margen_element_release(again);

    /* A string is freed, not released. Freeing a null string is fine. */
    margen_string_free((margen_string) { NULL, 0 });
    return 0;
}
