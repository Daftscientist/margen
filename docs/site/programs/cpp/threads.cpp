// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <algorithm>
#include <future>
#include <iostream>
#include <margen/margen.hpp>

int main() {
    margen::Window window({ .html = "<h1>Three small lemons</h1>" });
    margen::Element title = window.document().query_selector("h1").value();

    // Copy the text out. The worker never touches a Margen object.
    std::string text = title.text_content().value();
    auto words = std::async(std::launch::async, [text] {
        return 1 + std::count(text.begin(), text.end(), ' ');
    });

    title.set_attribute("data-words", std::to_string(words.get()));
    std::cout << title.get_attribute("data-words").value() << '\n';
}
