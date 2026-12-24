// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <margen/margen.hpp>

int main() {
    margen::Window window({ .html = "<p onclick=steal()>Nice <b>lemons</b><script>steal()</script></p>" });
    auto body = window.document().query_selector("body").value();

    while (auto script = body.query_selector("script, style, iframe"))
        script->remove();

    auto all = body.query_selector_all("*");
    for (uint32_t i = 0; i < all.length(); ++i) {
        auto element = margen::Element::downcast(*all.item(i)).value();
        for (auto name : { "onclick", "onload", "onerror", "style" })
            element.remove_attribute(name);
    }
    std::cout << body.inner_html() << '\n';
}
