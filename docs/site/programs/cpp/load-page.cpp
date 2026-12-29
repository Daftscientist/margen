// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <fstream>
#include <iostream>
#include <iterator>
#include <margen/margen.hpp>

const std::string site = "https://example.com/";

margen::load::Response answer(const margen::load::Request& request) {
    if (request.url() != site + "theme.css")
        return margen::load::Response(404);
    std::ifstream file("theme.css");
    std::string css(std::istreambuf_iterator<char>(file), {});
    return margen::load::Response(200).header("Content-Type", "text/css").body(css);
}

int main() {
    margen::Window window({
        .html = "<link rel=stylesheet href=theme.css><h1>Hello</h1>",
        .base_url = site,
        .engines = { margen::Engine::Style, margen::Load(answer) },
    });
    window.loaded();

    margen::Element title = window.document().query_selector("h1").value();
    std::cout << window.get_computed_style(title).get_property_value("color") << '\n';
}
