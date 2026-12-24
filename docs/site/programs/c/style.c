/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"

int main(void)
{
    margen_window* window = open_page("<style>p { color: teal; width: 50vw }</style><p>Lemon</p>");
    margen_document* document = margen_window_document(window);
    margen_element* p = find(document, "p");

    margen_css_style_declaration* style = NULL;
    margen_str none = { NULL, 0 };
    check(margen_window_get_computed_style(window, p, none, &style));

    const char* names[] = { "color", "width", "display" };
    for (int i = 0; i < 3; i++) {
        margen_string value;
        check(margen_css_style_declaration_get_property_value(style, S(names[i]), &value));
        print(value);
    }

    margen_css_style_declaration_release(style);
    margen_element_release(p);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
