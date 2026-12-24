// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <optional>
#include <margen/margen.hpp>

margen::Element make_card(const margen::Document& document) {
    margen::Element card = document.create_element("article");
    card.set_id("lemon");
    return card;
}

int main() {
    std::optional<margen::Element> card;
    {
        margen::Window window;
        card = make_card(window.document());
    }
    // The window is gone. The card is still ours.
    std::cout << card->id() << '\n';

    margen::Element same = *card;
    std::cout << std::boolalpha << (same == *card) << '\n';
}
