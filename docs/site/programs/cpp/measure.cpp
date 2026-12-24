// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <margen/margen.hpp>

constexpr auto page = R"(<!doctype html>
<style>body { margin: 20px } div { width: 50%; padding: 10px; height: 40px }</style>
<div>Lemon</div>)";

int main() {
    margen::Window window({
        .html = page,
        .width = 800,
        .engines = { margen::Engine::Style, margen::Engine::Layout },
    });
    auto div = window.document().query_selector("div").value();
    auto box = div.get_bounding_client_rect();
    std::cout << "at " << box.x() << ' ' << box.y() << '\n'
              << box.width() << " by " << box.height() << '\n';

    div.set_attribute("style", "width: 100px");
    std::cout << "now " << div.get_bounding_client_rect().width() << " wide\n";
}
