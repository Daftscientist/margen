// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// Apply CSS and read computed styles.
//
// The Style engine is one of the engines you list when you create the Window (see open_page in common.hpp). With it,
// get_computed_style gives what a browser gives a page's script: the value of every property after the cascade, with
// em, vw, inherit and media queries resolved against the element and the window's settings.
//
// Build and run: sh examples/cpp/run.sh LIBRARY

#include "common.hpp"

int main()
try {
    margen::Window window = open_page(/*dark=*/false, /*with_style=*/true);
    margen::Element card = required(window.document().query_selector(".card"), "the card");
    margen::Element heading = required(card.query_selector("h1"), "the heading");
    margen::Element link = required(card.query_selector("a"), "the link");

    // A computed style is a CSSStyleDeclaration; values come back as the web serializes them.
    margen::CSSStyleDeclaration style = window.get_computed_style(card);
    expect("card color", style.get_property_value("color"), "rgb(102, 51, 153)");
    expect("card display", style.get_property_value("display"), "block");
    // 50vw is half of the 800 pixel wide window.
    expect("card width", style.get_property_value("width"), "400px");

    // 2em is twice the 16 pixel default font size, and 1em of the margin is the heading's own font size.
    style = window.get_computed_style(heading);
    expect("heading font-size", style.get_property_value("font-size"), "32px");
    expect("heading margin-left", style.get_property_value("margin-left"), "32px");

    // color: inherit takes the card's colour.
    expect("link color", window.get_computed_style(link).get_property_value("color"), "rgb(102, 51, 153)");

    // The window's settings take part in the cascade: the media query matches a window that prefers a dark scheme.
    margen::Window dark = open_page(/*dark=*/true, /*with_style=*/true);
    margen::Element dark_card = required(dark.document().query_selector(".card"), "the card");
    expect("card color in a dark window", dark.get_computed_style(dark_card).get_property_value("color"), "rgb(255, 255, 255)");
    return 0;
} catch (const margen::DomException& error) {
    std::cerr << "failed: " << error.what() << '\n';
    return 1;
}
