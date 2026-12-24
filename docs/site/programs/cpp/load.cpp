// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <fstream>
#include <iostream>
#include <sstream>
#include <margen/margen.hpp>

// Your own source of files: a folder, a cache, an HTTP client.
std::string fetch(const std::string& name) {
    std::stringstream text;
    text << std::ifstream(name).rdbuf();
    return text.str();
}

int main() {
    margen::Window window({
        .html = "<link rel=stylesheet href=theme.css><h1>Hello</h1>",
        .engines = { margen::Engine::Style },
    });
    margen::Document document = window.document();

    while (auto link = document.query_selector("link[rel=stylesheet]")) {
        margen::Element style = document.create_element("style");
        style.set_text_content(fetch(link->get_attribute("href").value()));
        link->parent_node()->replace_child(style, *link);
    }

    margen::Element title = document.query_selector("h1").value();
    std::cout << window.get_computed_style(title).get_property_value("color") << '\n';
}
