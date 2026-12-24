/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"
#include <string.h>

static void answer(void* user_data, const margen_load_request* request, margen_load_reply* reply)
{
    (void)user_data;
    char url[256] = "";
    margen_load_request_url(request, url, sizeof url);
    FILE* file = strcmp(url, "https://example.com/theme.css") == 0 ? fopen("theme.css", "rb") : NULL;
    if (!file) {
        margen_load_reply_send(reply, margen_load_response_new(404));
        return;
    }
    uint8_t css[1024];
    size_t length = fread(css, 1, sizeof css, file);
    fclose(file);

    margen_load_response* response = margen_load_response_new(200);
    margen_load_response_set_header(response, S("Content-Type"), S("text/css"));
    margen_load_response_set_body(response, css, length);
    margen_load_reply_send(reply, response);
}

int main(void)
{
    margen_load_hook* hook = margen_load_hook_new(answer, NULL, NULL);
    const margen_engine engines[] = { MARGEN_ENGINE_STYLE, MARGEN_ENGINE_LOAD };
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = S("<link rel=stylesheet href=theme.css><h1>Hello</h1>");
    init.base_url = S("https://example.com/");
    init.engines = engines;
    init.engine_count = 2;
    init.load_hook = hook;

    margen_window* window = NULL;
    check(margen_window_new(&init, &window));
    margen_load_hook_release(hook);
    check(margen_window_loaded(window));

    margen_document* document = margen_window_document(window);
    margen_element* title = find(document, "h1");
    margen_css_style_declaration* computed = NULL;
    margen_string color;
    check(margen_window_get_computed_style(window, title, S(NULL), &computed));
    check(margen_css_style_declaration_get_property_value(computed, S("color"), &color));
    print(color);

    margen_css_style_declaration_release(computed);
    margen_element_release(title);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
