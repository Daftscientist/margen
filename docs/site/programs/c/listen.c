/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"

/* Margen calls this from inside dispatch_event. user_data is the pointer you gave. */
static void on_click(void* user_data, margen_event* event)
{
    int* clicks = user_data;
    ++*clicks;
    print(margen_event_type(event));
}

int main(void)
{
    margen_window* window = open_page("<button>Buy</button>");
    margen_document* document = margen_window_document(window);
    margen_element* button = find(document, "button");
    margen_event_target* target = margen_element_as_event_target(button);

    int clicks = 0;
    margen_event_listener* listener = margen_event_listener_new(on_click, &clicks, NULL);
    check(margen_event_target_add_event_listener(target, S("click"), listener, NULL));

    margen_event* click = NULL;
    bool allowed;
    check(margen_event_new(S("click"), NULL, &click));
    check(margen_event_target_dispatch_event(target, click, &allowed));
    printf("%d click\n", clicks);

    margen_event_release(click);
    margen_event_listener_release(listener);
    margen_element_release(button);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
