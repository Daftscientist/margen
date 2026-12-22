// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// Parse HTML and read the document with the web's DOM.
//
// A Window is the one object you create: it parses the page you give it, as a browser would, and from there on
// everything is the standard DOM with the web's names in C++'s spelling (querySelector is query_selector).
//
// The classes are header-only over the C API: each one holds a counted reference to an engine object and releases it
// when it goes out of scope, strings go in as std::string_view and come out as std::string, and a failed call throws
// margen::DomException.
//
// Build and run: sh examples/cpp/run.sh LIBRARY

#include "common.hpp"

int main()
try {
    // The content, the settings of a browser window and, here, no engines: the document is only parsed.
    margen::Window window = open_page();
    margen::Document document = window.document();
    expect("viewport", std::to_string(window.inner_width()) + " x " + std::to_string(window.inner_height()), "800 x 600");

    // query_selector gives an empty optional when nothing matches, and throws only for a selector that is not valid.
    margen::Element title = required(document.query_selector("title"), "the title");
    expect("title", title.text_content().value_or(""), "Ada Lovelace");

    margen::Element card = required(document.query_selector(".card"), "the card");
    expect("card", "<" + card.tag_name() + "> id=" + card.id() + " class=" + card.class_name(), "<ARTICLE> id=profile class=card");

    // Elements are searched like documents are, and text_content joins the text of everything inside.
    margen::Element heading = required(card.query_selector("h1"), "the heading");
    expect("heading", heading.text_content().value_or(""), "Ada Lovelace");
    margen::Element paragraph = required(card.query_selector("p"), "the paragraph");
    expect("paragraph", paragraph.text_content().value_or(""), "Mathematician and first programmer.");

    // An attribute is what the page says; the href property is what the page means, resolved against the base URL.
    margen::Element link = required(card.query_selector("a"), "the link");
    expect("link text", link.text_content().value_or(""), "Profile");
    expect("link attribute href", link.get_attribute("href").value_or(""), "ada");
    // href belongs to the <a> element's own interface, so the element is viewed as one first.
    std::optional<margen::HTMLAnchorElement> anchor = margen::HTMLAnchorElement::downcast(link);
    if (!anchor)
        throw std::runtime_error("an <a> is an HTMLAnchorElement");
    expect("link property href", anchor->href(), "https://example.com/users/ada");

    expect("children of the card", child_tags(card), "H1, P, A");
    return 0;
} catch (const margen::DomException& error) {
    std::cerr << "failed: " << error.what() << '\n';
    return 1;
}
