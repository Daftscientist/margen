// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <margen/margen.hpp>

int main() {
    margen::Window window({ .html = "<main></main>" });
    margen::Element main = window.document().query_selector("main").value();

    main.set_inner_html("<h1>Lemons<p>Back in stock");
    std::cout << main.inner_html() << '\n';
}
