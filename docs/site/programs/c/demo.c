/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"

static void sell_out(void* user_data, margen_event* event)
{
    (void)event;
    margen_dom_token_list* classes = margen_element_class_list(user_data);
    check(margen_dom_token_list_add(classes, (margen_str_slice) { (margen_str[]) { S("sold") }, 1 }));
    margen_dom_token_list_release(classes);
}

int main(void)
{
    char html[4096];
    FILE* file = fopen("shop.html", "rb");
    if (!file)
        return 1;
    size_t length = fread(html, 1, sizeof html, file);
    fclose(file);

    margen_window_init init;
    margen_window_init_default(&init);
    init.html = (margen_str) { html, length };
    margen_window* window = NULL;
    margen_element* lemon = NULL;

    /* [step open] */
    margen_status opened = margen_window_new(&init, &window);
    /* [step end] */
    check(opened);
    /* [step draw] */
    int drawn = system("html-to-png --scale 2 shop.html shop.png");
    /* [step end] */
    if (drawn != 0)
        return 1;
    margen_document* document = margen_window_document(window);
    /* [step add] */
    check(margen_document_create_element(document, S("button"), NULL, &lemon));
    /* [step end] */

    margen_event_target* target = margen_element_as_event_target(lemon);
    margen_event_listener* on_click = margen_event_listener_new(sell_out, lemon, NULL);
    /* [step tap] */
    check(margen_event_target_add_event_listener(target, S("click"), on_click, NULL));
    /* [step end] */

    check(margen_element_set_id(lemon, S("lemon")));
    margen_element* body = find(document, "body");
    margen_node* added = NULL;
    check(margen_node_append_child(margen_element_as_node(body), margen_element_as_node(lemon), &added));
    margen_event* click = NULL;
    bool allowed;
    check(margen_event_new(S("click"), NULL, &click));
    check(margen_event_target_dispatch_event(target, click, &allowed));

    margen_string id = margen_element_id(lemon), classes = margen_element_class_name(lemon);
    printf("%s %s\n", id.data, classes.data);
    margen_string_free(id);
    margen_string_free(classes);

    margen_event_release(click);
    margen_node_release(added);
    margen_element_release(body);
    margen_event_listener_release(on_click);
    margen_element_release(lemon);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
