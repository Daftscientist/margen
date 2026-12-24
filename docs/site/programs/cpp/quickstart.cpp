// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <margen/margen.hpp>

int main() {
    const char* html = R"(
      <style>.on { color: red }</style>
      <h1>Hello</h1>)";
    margen::Window window({
        .html = html,
        .engines = { margen::Engine::Style },
    });

    auto title = window.document().query_selector("h1").value();
    title.set_text_content("Hello from C++");
    title.class_list().add({ "on" });

    auto style = window.get_computed_style(title);
    std::cout << title.text_content().value() << '\n';
    std::cout << style.get_property_value("color") << '\n';
}
