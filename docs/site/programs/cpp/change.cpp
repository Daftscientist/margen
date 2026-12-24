// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <margen/margen.hpp>

int main() {
    margen::Window window({ .html = "<ul><li>Lemon</li></ul>" });
    margen::Document document = window.document();
    margen::Element list = document.query_selector("ul").value();

    margen::Element plum = document.create_element("li");
    plum.set_text_content("Plum");
    plum.set_attribute("data-price", "0.30");
    list.append_child(plum);
    std::cout << plum.get_attribute("data-price").value() << '\n';

    document.query_selector("li")->remove();
    std::cout << list.outer_html() << '\n';
}
