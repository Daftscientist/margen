// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <margen/margen.hpp>

int main() {
    margen::Window window({ .html = "<form><input name=fruit required><input name=note></form>" });
    auto document = window.document();
    auto fruit = margen::HTMLInputElement::downcast(*document.query_selector("[name=fruit]")).value();
    auto form = margen::HTMLFormElement::downcast(*document.query_selector("form")).value();

    std::cout << std::boolalpha << "empty: " << form.check_validity() << '\n';
    fruit.set_value("lemon");
    std::cout << "filled: " << form.check_validity() << '\n';
}
