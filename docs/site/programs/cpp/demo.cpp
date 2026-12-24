// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <margen/margen.hpp>

int main() {
    std::stringstream file;
    file << std::ifstream("shop.html").rdbuf();
    const std::string html = file.str();

    // [step open]
    margen::Window window({ .html = html });
    // [step draw]
    int drawn = std::system("html-to-png --scale 2 shop.html shop.png");
    // [step add]
    auto lemon = window.document().create_element("button");
    // [step end]

    auto sell_out = margen::EventListener::create([&](const margen::Event&) { lemon.class_list().add({ "sold" }); });
    // [step tap]
    lemon.add_event_listener("click", &sell_out);
    // [step end]

    if (drawn != 0)
        return 1;
    lemon.set_id("lemon");
    window.document().query_selector("body")->append_child(lemon);
    lemon.dispatch_event(margen::Event::create("click"));
    std::cout << lemon.id() << ' ' << lemon.class_name() << '\n';
}
