// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <margen/margen.hpp>

int main() {
    margen::Window window({
        .html = "<!doctype html><div style='content-visibility: auto'>Lemon</div>",
        .engines = { margen::Engine::Style, margen::Engine::Layout },
    });
    auto div = window.document().query_selector("div").value();
    try {
        div.get_bounding_client_rect();
    } catch (const margen::DomException& error) {
        std::cout << error.what() << '\n';
    }
}
