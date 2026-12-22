// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <future>
#include <iostream>
#include <margen/margen.hpp>

int main() {
    margen::Window window({ .html = "<h1>Three small lemons</h1>" });
    margen::Element title = window.document().query_selector("h1").value();

    // The worker uses the same element. No lock is needed.
    auto worker = std::async(std::launch::async, [title] {
        title.set_text_content("Four small lemons");
    });
    worker.get();

    std::cout << title.text_content().value() << '\n';
}
