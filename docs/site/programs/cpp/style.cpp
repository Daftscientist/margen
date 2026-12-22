// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <margen/margen.hpp>

constexpr auto page = R"(
<style>
  p { color: teal; width: 50vw; margin-left: 2em }
  @media (prefers-color-scheme: dark) { p { color: gold } }
</style>
<p>Lemon</p>)";

int main() {
    for (auto scheme : { "light", "dark" }) {
        margen::Window window({
            .html = page,
            .width = 800,
            .color_scheme = scheme,
            .engines = { margen::Engine::Style },
        });
        auto p = window.document().query_selector("p").value();
        auto style = window.get_computed_style(p);
        std::cout << scheme << ": " << style.get_property_value("color") << ' '
                  << style.get_property_value("width") << '\n';
    }
}
