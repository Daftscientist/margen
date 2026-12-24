// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <margen/margen.hpp>

int main() {
    margen::Window window({
        .html = "<style>h1 { color: teal } .old { color: red } p a { color: blue }</style><h1>Lemons</h1><p>Fresh.</p>",
        .engines = { margen::Engine::Style },
    });
    auto document = window.document();
    auto sheet = margen::CSSStyleSheet::downcast(*document.style_sheets().item(0)).value();

    auto rules = sheet.css_rules();
    for (uint32_t i = 0; i < rules.length(); ++i) {
        auto rule = margen::CSSStyleRule::downcast(*rules.item(i));
        if (rule && !document.query_selector(rule->selector_text()))
            std::cout << "unused: " << rule->selector_text() << '\n';
    }
}
