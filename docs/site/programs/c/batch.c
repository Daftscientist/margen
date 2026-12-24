/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"

/* Runs on Margen's own thread, so each call in here is direct. */
static void count_up(void* data)
{
    char number[16];
    for (int n = 1; n <= 1000; n++) {
        snprintf(number, sizeof number, "%d", n);
        check(margen_element_set_attribute(data, S("data-count"), S(number)));
    }
}

int main(void)
{
    margen_window* window = open_page("<h1>Lemons</h1>");
    margen_document* document = margen_window_document(window);
    margen_element* title = find(document, "h1");

    if (!margen_run_on_document_thread(count_up, title))
        return 1;

    margen_string count;
    check(margen_element_get_attribute(title, S("data-count"), &count));
    print(count);

    margen_element_release(title);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
