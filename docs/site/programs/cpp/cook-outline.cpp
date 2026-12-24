// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <margen/margen.hpp>

void print(const margen::Element& element, int depth) {
    std::cout << std::string(depth * 2, ' ') << element.local_name() << '\n';
    for (auto child = element.first_element_child(); child; child = child->next_element_sibling())
        print(*child, depth + 1);
}

int main() {
    margen::Window window({ .html = "<article><h1>Lemons</h1><p>Fresh, <b>today</b>.</p></article>" });
    print(window.document().query_selector("article").value(), 0);
}
