// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// Change the document and its styles through the web API, and see the result.
//
// The document is live. A computed style you hold follows every change to the document, so reading it again shows
// what the change did to the cascade, without asking the window anything.
//
// Build and run: sh examples/cpp/run.sh LIBRARY

#include "common.hpp"

// The element's style property, which only HTML elements have: the element is viewed as an HTMLElement first.
static margen::CSSStyleProperties inline_style_of(const margen::Element& element)
{
    std::optional<margen::HTMLElement> html = margen::HTMLElement::downcast(element);
    if (!html)
        throw std::runtime_error("the page's elements are HTML elements");
    return html->style();
}

int main()
try {
    margen::Window window = open_page(/*dark=*/false, /*with_style=*/true);
    margen::Document document = window.document();
    margen::Element card = required(document.query_selector(".card"), "the card");

    // Take the card's computed style once. It is live, so it shows the card as it is whenever it is read.
    margen::CSSStyleDeclaration style = window.get_computed_style(card);
    expect("before", "class=" + card.class_name() + " color=" + style.get_property_value("color"), "class=card color=rgb(102, 51, 153)");

    // Change the document: a class turns on the .card.active rule.
    card.class_list().add({ "active" });
    expect("after class_list.add", "class=" + card.class_name() + " color=" + style.get_property_value("color"), "class=card active color=rgb(255, 99, 71)");

    // Change a style: an HTML element's style is a CSSStyleDeclaration over its style attribute, and an inline style
    // beats the style sheet's rules. Removing the property gives the sheet's rule back.
    margen::CSSStyleProperties inline_style = inline_style_of(card);
    inline_style.set_property("color", "teal");
    expect("after style.set_property", "class=" + card.class_name() + " color=" + style.get_property_value("color"), "class=card active color=rgb(0, 128, 128)");
    inline_style.remove_property("color");
    expect("after style.remove_property", "class=" + card.class_name() + " color=" + style.get_property_value("color"), "class=card active color=rgb(255, 99, 71)");

    // Change text.
    margen::Element heading = required(card.query_selector("h1"), "the heading");
    heading.set_text_content("Ada, Countess of Lovelace");
    expect("heading", heading.text_content().value_or(""), "Ada, Countess of Lovelace");

    // Add an element: create it, give it text and a style, and append it to the card.
    margen::Element note = document.create_element("p");
    note.set_text_content("Wrote the first program.");
    inline_style_of(note).set_property("font-weight", "bold");
    card.append_child(note);
    expect("children after appending", child_tags(card), "H1, P, A, P");
    expect("new paragraph font-weight", window.get_computed_style(note).get_property_value("font-weight"), "700");

    // Remove an element: it leaves the document and query_selector no longer finds it.
    margen::Element link = required(card.query_selector("a"), "the link");
    link.remove();
    expect("children after removing the link", child_tags(card), "H1, P, P");
    if (card.query_selector("a"))
        throw std::runtime_error("the link is gone");
    return 0;
} catch (const margen::DomException& error) {
    std::cerr << "failed: " << error.what() << '\n';
    return 1;
}
