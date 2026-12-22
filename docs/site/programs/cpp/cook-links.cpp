// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <margen/margen.hpp>

int main() {
    margen::Window window({
        .html = "<a href=/fruit>Fruit</a> <a href=lemon>Lemon</a> <a>No link</a>",
        .base_url = "https://example.com/shop/",
    });

    auto links = window.document().query_selector_all("a[href]");
    for (uint32_t i = 0; i < links.length(); ++i)
        std::cout << margen::HTMLAnchorElement::downcast(*links.item(i))->href() << '\n';
}
