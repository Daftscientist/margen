// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <margen/margen.hpp>

int main() {
    margen::Window window({ .html = "<ul></ul>" });

    unsigned count = window.batch([&] {
        margen::Document document = window.document();
        margen::Element list = document.query_selector("ul").value();
        for (int n = 0; n < 1000; ++n)
            list.append_child(document.create_element("li"));
        return list.child_element_count();
    });
    std::cout << count << " items\n";
}
