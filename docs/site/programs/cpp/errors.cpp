// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <margen/margen.hpp>

int main() {
    margen::Window window;
    margen::Document document = window.document();

    try {
        document.query_selector("!!");
    } catch (const margen::DomException& error) {
        std::cout << error.name() << ' ' << error.code() << '\n';
    }

    if (!document.query_selector("h1"))
        std::cout << "no match, no exception\n";
}
