// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <margen/margen.hpp>

int main() {
    margen::Window window({ .html = R"(
        <ul id=basket>
          <li class=fruit>Lemon</li>
          <li class=fruit>Plum</li>
          <li>Bread</li>
        </ul>)" });
    margen::Document document = window.document();

    if (auto fruit = document.query_selector(".fruit"))
        std::cout << fruit->text_content().value() << '\n';

    margen::NodeList all = document.query_selector_all("#basket .fruit");
    for (uint32_t i = 0; i < all.length(); ++i)
        std::cout << i << ": " << all.item(i)->text_content().value() << '\n';

    std::cout << std::boolalpha << document.query_selector("table").has_value() << '\n';
}
