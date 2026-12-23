// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// Handle errors.
//
// A call that can fail throws margen::DomException. It has the web's name() ("SyntaxError"), the legacy code() and a
// message() that says what went wrong. Nothing that is merely absent is an error: a selector that matches nothing gives
// an empty std::optional, as querySelector gives null.
//
// Build and run: sh examples/cpp/run.sh LIBRARY

#include "common.hpp"

// The name of the error a call throws; a call that does not fail is a mistake in this example.
template <typename Call>
std::string error_name(Call&& call)
{
    try {
        call();
    } catch (const margen::DomException& error) {
        return error.name();
    }
    return "no error";
}

int main()
try {
    margen::Window window = open_page(); // no engines: no computed styles
    margen::Document document = window.document();
    margen::Element card = required(document.query_selector(".card"), "the card");
    margen::Element heading = required(card.query_selector("h1"), "the heading");

    // Absent is not an error.
    expect("query_selector(\".missing\")", document.query_selector(".missing") ? "found" : "no match, no error", "no match, no error");

    // These are errors, each with the name a browser gives it.
    expect("query_selector(\"!!\")", error_name([&] { document.query_selector("!!"); }), "SyntaxError");
    expect("create_element(\"not a name\")", error_name([&] { document.create_element("not a name"); }), "InvalidCharacterError");
    expect("appending the card to its own heading", error_name([&] { heading.append_child(card); }), "HierarchyRequestError");

    // The window's engines are checked too. This window runs none, so it has no computed styles; the error names what to add.
    try {
        window.get_computed_style(card);
        throw std::runtime_error("a window without the Style engine has no computed styles");
    } catch (const margen::DomException& error) {
        expect("get_computed_style without the Style engine", error.name(), "NotSupportedError");
        std::cout << "  the message says: " << error.message() << '\n';
        if (error.message().find("MARGEN_ENGINE_STYLE") == std::string::npos)
            throw std::runtime_error("the message names the engine to add");
    }

    // A setting the window refuses is refused when it is made, with the error of the web for it.
    expect("a colour scheme of \"sepia\"", error_name([] { margen::Window refused({ .color_scheme = "sepia" }); }), "TypeError");
    // Layout works from computed styles, so a window that lists it must list Style too.
    expect("the Layout engine without the Style engine",
        error_name([] { margen::Window refused({ .engines = { margen::Engine::Layout } }); }), "NotSupportedError");
    return 0;
} catch (const std::exception& error) {
    std::cerr << "failed: " << error.what() << '\n';
    return 1;
}
