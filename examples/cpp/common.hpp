// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// What the C++ examples share: the page they all read, and the little functions that check what they print.
// None of it is Margen's API; the examples are the part to copy.
#ifndef MARGEN_EXAMPLES_COMMON_HPP
#define MARGEN_EXAMPLES_COMMON_HPP

#include <margen/margen.hpp>

#include <cstdlib>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

// The page every example reads. Nothing is fetched: the style sheet is inside the page.
inline constexpr std::string_view PAGE = R"(<!doctype html>
<title>Ada Lovelace</title>
<style>
  .card { color: rebeccapurple; width: 50vw }
  .card.active { color: tomato }
  @media (prefers-color-scheme: dark) { .card { color: white } }
  h1 { font-size: 2em; margin-left: 1em }
  a { color: inherit }
</style>
<article class="card" id="profile">
  <h1>Ada Lovelace</h1>
  <p>Mathematician and <em>first programmer</em>.</p>
  <a href="ada">Profile</a>
</article>)";

// A window on the page. `dark` asks for the dark colour scheme and `with_style` for the style engine.
inline margen::Window open_page(bool dark = false, bool with_style = false)
{
    margen::WindowInit init { .html = PAGE, .base_url = "https://example.com/users/", .width = 800, .height = 600 };
    if (dark)
        init.color_scheme = "dark";
    if (with_style)
        init.engines = { margen::Engine::Style };
    return margen::Window(init);
}

// An element a query gave, which is empty when nothing matched; stops the program for an element the page must have.
inline margen::Element required(std::optional<margen::Element> element, std::string_view what)
{
    if (!element) {
        std::cerr << what << " is not in the document\n";
        std::exit(1);
    }
    return *element;
}

// Prints "label: actual" and stops the program if it is not what the example says it should be.
inline void expect(std::string_view label, const std::string& actual, std::string_view expected)
{
    std::cout << label << ": " << actual << '\n';
    if (actual != expected) {
        std::cerr << label << ": expected \"" << expected << "\"\n";
        std::exit(1);
    }
}

// The tag names of an element's children, as "H1, P, A".
inline std::string child_tags(const margen::Element& parent)
{
    margen::HTMLCollection children = parent.children();
    std::string tags;
    for (uint32_t index = 0; index < children.length(); ++index) {
        if (index)
            tags += ", ";
        tags += children.item(index)->tag_name();
    }
    return tags;
}

#endif
