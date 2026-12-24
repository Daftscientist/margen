// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <margen/margen.hpp>

int main() {
    margen::Window phone({
        .html = "<h1>Hello</h1>",
        .width = 390,
        .height = 844,
        .device_pixel_ratio = 3,
        .color_scheme = "dark",
    });
    std::cout << phone.inner_width() << ' ' << phone.inner_height() << ' ' << phone.device_pixel_ratio() << '\n';

    try {
        margen::Window wrong({ .color_scheme = "sepia" });
    } catch (const margen::DomException& error) {
        std::cout << error.name() << '\n';
    }
}
