/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"
#include <pthread.h>

/* The worker uses the same element as main. No lock is needed. */
static void* rename_title(void* data)
{
    margen_element* title = data;
    check(margen_element_set_attribute(title, S("id"), S("lemon")));
    margen_element_release(title);
    return NULL;
}

int main(void)
{
    margen_window* window = open_page("<h1>Lemons</h1>");
    margen_document* document = margen_window_document(window);
    margen_element* title = find(document, "h1");

    /* The worker gets a reference of its own, and releases it. */
    pthread_t worker;
    pthread_create(&worker, NULL, rename_title, margen_element_retain(title));
    pthread_join(worker, NULL);
    print(margen_element_id(title));

    margen_element_release(title);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
