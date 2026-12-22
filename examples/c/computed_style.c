/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * Apply CSS and read computed styles.
 *
 * The style engine is one of the engines you list when you create the window (see open_page in common.h). With it,
 * margen_window_get_computed_style gives what a browser gives a page's script: the value of every property after the
 * cascade, with em, vw, inherit and media queries resolved against the element and the window's settings.
 *
 * Build and run: sh examples/c/run.sh LIBRARY
 */
#include "common.h"

int main(void)
{
    margen_window* window = open_page(false, true);
    margen_document* document = margen_window_document(window);
    margen_element* card = NULL;
    CHECK(margen_document_query_selector(document, margen_str_from_cstr(".card"), &card));
    required(card, "the card");
    margen_element* heading = select_in(card, "h1");
    margen_element* link = select_in(card, "a");

    /* Values come back as the web serializes them. */
    margen_css_style_declaration* style = computed_style(window, card);
    expect_style("card color", style, "color", "rgb(102, 51, 153)");
    expect_style("card display", style, "display", "block");
    /* 50vw is half of the 800 pixel wide window. */
    expect_style("card width", style, "width", "400px");
    margen_css_style_declaration_release(style);

    /* 2em is twice the 16 pixel default font size, and 1em of the margin is the heading's own font size. */
    style = computed_style(window, heading);
    expect_style("heading font-size", style, "font-size", "32px");
    expect_style("heading margin-left", style, "margin-left", "32px");
    margen_css_style_declaration_release(style);

    /* color: inherit takes the card's colour. */
    style = computed_style(window, link);
    expect_style("link color", style, "color", "rgb(102, 51, 153)");
    margen_css_style_declaration_release(style);

    /* The window's settings take part in the cascade: the media query matches a window that prefers a dark scheme. */
    margen_window* dark = open_page(true, true);
    margen_document* dark_document = margen_window_document(dark);
    margen_element* dark_card = NULL;
    CHECK(margen_document_query_selector(dark_document, margen_str_from_cstr(".card"), &dark_card));
    style = computed_style(dark, required(dark_card, "the card"));
    expect_style("card color in a dark window", style, "color", "rgb(255, 255, 255)");
    margen_css_style_declaration_release(style);

    margen_element_release(dark_card);
    margen_document_release(dark_document);
    margen_window_release(dark);
    margen_element_release(link);
    margen_element_release(heading);
    margen_element_release(card);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
