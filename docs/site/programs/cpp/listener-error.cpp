// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <stdexcept>
#include <margen/margen.hpp>

int main() {
    margen::set_callback_error_handler([](std::exception_ptr error) {
        try {
            std::rethrow_exception(error);
        } catch (const std::exception& e) {
            std::cout << "caught: " << e.what() << '\n';
        }
    });

    margen::Window window;
    margen::Element button = window.document().create_element("button");
    auto listener = margen::EventListener::create([](const margen::Event&) { throw std::runtime_error("out of lemons"); });
    button.add_event_listener("click", &listener);
    button.dispatch_event(margen::Event::create("click"));
}
