/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"

static void show(const char* scheme)
{
    static const margen_engine engines[] = { MARGEN_ENGINE_STYLE };
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = S("<style>p { color: black } @media (prefers-color-scheme: dark) { p { color: gold } }</style><p>Hi");
    init.color_scheme = S(scheme);
    init.engines = engines;
    init.engine_count = 1;

    margen_window* window = NULL;
    check(margen_window_new(&init, &window));
    margen_document* document = margen_window_document(window);
    margen_element* p = find(document, "p");
    margen_css_style_declaration* style = NULL;
    margen_string color;
    check(margen_window_get_computed_style(window, p, S(NULL), &style));
    check(margen_css_style_declaration_get_property_value(style, S("color"), &color));
    printf("%s: ", scheme);
    print(color);

    margen_css_style_declaration_release(style);
    margen_element_release(p);
    margen_document_release(document);
    margen_window_release(window);
}

int main(void)
{
    show("light");
    show("dark");
    return 0;
}
