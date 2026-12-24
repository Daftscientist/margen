// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <margen/margen.hpp>

int main() {
    margen::Window window({
        .html = "<style>.sale { color: red }</style><p>Lemon</p>",
        .engines = { margen::Engine::Style },
    });
    margen::Element p = window.document().query_selector("p").value();
    margen::CSSStyleDeclaration style = window.get_computed_style(p);
    std::cout << style.get_property_value("color") << '\n';

    p.class_list().add({ "sale" });
    std::cout << style.get_property_value("color") << '\n';

    margen::HTMLElement::downcast(p)->style().set_property("color", "blue");
    std::cout << style.get_property_value("color") << '\n';
}
