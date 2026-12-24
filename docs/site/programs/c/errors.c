/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"

int main(void)
{
    margen_window* window = open_page("<p>Lemon</p>");
    margen_document* document = margen_window_document(window);
    margen_element* found = NULL;

    margen_status status = margen_document_query_selector(document, S("!!"), &found);
    if (status != MARGEN_OK)
        printf("%d\n", (int)status), print(margen_last_error_name());

    status = margen_document_query_selector(document, S("h1"), &found);
    if (status == MARGEN_OK && !found)
        printf("no match, no error\n");

    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
