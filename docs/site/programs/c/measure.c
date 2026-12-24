/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"

int main(void)
{
    const margen_engine engines[] = { MARGEN_ENGINE_STYLE, MARGEN_ENGINE_LAYOUT };
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = S("<!doctype html>"
                  "<style>body { margin: 20px } div { width: 50%; padding: 10px; height: 40px }</style>"
                  "<div>Lemon</div>");
    init.width = 800;
    init.engines = engines;
    init.engine_count = 2;
    margen_window* window = NULL;
    check(margen_window_new(&init, &window));

    margen_document* document = margen_window_document(window);
    margen_element* div = find(document, "div");
    margen_dom_rect* box = NULL;
    check(margen_element_get_bounding_client_rect(div, &box));
    printf("at %g %g\n", margen_dom_rect_x(box), margen_dom_rect_y(box));
    printf("%g by %g\n", margen_dom_rect_width(box), margen_dom_rect_height(box));

    margen_dom_rect_release(box);
    margen_element_release(div);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
