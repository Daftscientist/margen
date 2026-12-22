/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"
#include <pthread.h>

/* A worker may not use an element. It may give its reference back. */
static void* finish(void* element)
{
    margen_element_release_later(element);
    return NULL;
}

int main(void)
{
    margen_window* window = open_page("<h1>Lemons</h1>");
    margen_document* document = margen_window_document(window);
    margen_element* title = find(document, "h1");

    pthread_t worker;
    pthread_create(&worker, NULL, finish, title);
    pthread_join(worker, NULL);
    printf("%zu released\n", margen_drain_release_queue());

    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
