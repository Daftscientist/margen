// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <margen/margen.hpp>

int main() {
    margen::Window window({
        .html = "<style>.on { color: tomato }</style><h1>Hello</h1>",
        .engines = { margen::Engine::Style },
    });

    margen::Element title = window.document().query_selector("h1").value();
    title.set_text_content("Hello from C++");
    title.class_list().add({ "on" });

    std::cout << title.text_content().value() << '\n';
    std::cout << window.get_computed_style(title).get_property_value("color") << '\n';
}
