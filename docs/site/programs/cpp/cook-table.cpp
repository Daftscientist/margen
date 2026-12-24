// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <map>
#include <margen/margen.hpp>

int main() {
    const std::map<std::string, std::string> prices = { { "Lemon", "0.40" }, { "Plum & lime", "0.30" } };

    margen::Window window({ .html = "<table></table>" });
    auto table = margen::HTMLTableElement::downcast(*window.document().query_selector("table")).value();

    for (const auto& [name, price] : prices) {
        auto row = table.insert_row();
        row.insert_cell().set_text_content(name);
        row.insert_cell().set_text_content(price);
    }
    std::cout << table.outer_html() << '\n';
}
