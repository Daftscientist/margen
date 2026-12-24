// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <margen/margen.hpp>

int main() {
    margen::Window window({ .html = "<form><button>Buy</button></form>" });
    margen::Element form = window.document().query_selector("form").value();
    margen::Element button = window.document().query_selector("button").value();

    int clicks = 0;
    auto listener = margen::EventListener::create([&](const margen::Event& event) {
        ++clicks;
        std::cout << "heard " << event.type() << '\n';
    });
    form.add_event_listener("click", &listener);

    button.dispatch_event(margen::Event::create("click", margen::EventInit { .bubbles = true }));
    std::cout << clicks << " click\n";
}
