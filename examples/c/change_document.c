/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * Change the document and its styles through the web API, and see the result.
 *
 * The document is live. A computed style you hold follows every change to the document, so reading it again shows
 * what the change did to the cascade, without asking the window anything.
 *
 * Build and run: sh examples/c/run.sh LIBRARY
 */
#include "common.h"

/* The card's class and colour, read together: "class=card color=rgb(...)". */
static void expect_card(const char* label, margen_element* card, margen_css_style_declaration* style, const char* expected)
{
    margen_string class_name = margen_element_class_name(card);
    margen_string color;
    CHECK(margen_css_style_declaration_get_property_value(style, margen_str_from_cstr("color"), &color));
    char line[128];
    snprintf(line, sizeof line, "class=%.*s color=%.*s", (int)class_name.len, class_name.data, (int)color.len, color.data);
    margen_string_free(class_name);
    margen_string_free(color);
    expect_text(label, line, expected);
}

/* The element's style property, which only HTML elements have: a CSSStyleDeclaration over its style attribute. The element is
   viewed as an HTMLElement first (NULL if it is not one; the downcast does not change the reference count, so there is
   nothing to release). Release the result with margen_css_style_declaration_release. */
static margen_css_style_declaration* inline_style(margen_element* element)
{
    margen_html_element* html = margen_html_element_downcast(margen_element_as_event_target(element));
    if (!html)
        die("the page's elements are HTML elements");
    margen_css_style_properties* properties = margen_html_element_style(html);
    return margen_css_style_properties_as_css_style_declaration(properties);
}

int main(void)
{
    margen_window* window = open_page(false, true);
    margen_document* document = margen_window_document(window);
    margen_element* card = NULL;
    CHECK(margen_document_query_selector(document, margen_str_from_cstr(".card"), &card));
    required(card, "the card");
    char line[128];

    /* Take the card's computed style once. It is live, so it shows the card as it is whenever it is read. */
    margen_css_style_declaration* style = computed_style(window, card);
    expect_card("before", card, style, "class=card color=rgb(102, 51, 153)");

    /* Change the document: a class turns on the .card.active rule. add takes any number of tokens, as a slice. */
    margen_dom_token_list* classes = margen_element_class_list(card);
    const margen_str tokens[] = { margen_str_from_cstr("active") };
    margen_str_slice token_slice = { tokens, 1 };
    CHECK(margen_dom_token_list_add(classes, token_slice));
    margen_dom_token_list_release(classes);
    expect_card("after class_list.add", card, style, "class=card active color=rgb(255, 99, 71)");

    /* Change a style: an inline style beats the style sheet's rules. Removing the property gives the sheet's rule back. */
    margen_css_style_declaration* inline_card_style = inline_style(card);
    CHECK(margen_css_style_declaration_set_property(inline_card_style, margen_str_from_cstr("color"), margen_str_from_cstr("teal"), (margen_str) { NULL, 0 }));
    expect_card("after style.set_property", card, style, "class=card active color=rgb(0, 128, 128)");
    margen_string removed;
    CHECK(margen_css_style_declaration_remove_property(inline_card_style, margen_str_from_cstr("color"), &removed));
    margen_string_free(removed); /* the value the property had */
    expect_card("after style.remove_property", card, style, "class=card active color=rgb(255, 99, 71)");
    margen_css_style_declaration_release(inline_card_style);

    /* Change text. */
    margen_element* heading = select_in(card, "h1");
    CHECK(margen_node_set_text_content(margen_element_as_node(heading), margen_str_from_cstr("Ada, Countess of Lovelace")));
    expect_text_content("heading", heading, "Ada, Countess of Lovelace");

    /* Add an element: create it, give it text and a style, and append it to the card. */
    margen_element* note = NULL;
    CHECK(margen_document_create_element(document, margen_str_from_cstr("p"), NULL, &note));
    CHECK(margen_node_set_text_content(margen_element_as_node(note), margen_str_from_cstr("Wrote the first program.")));
    margen_css_style_declaration* inline_note_style = inline_style(note);
    CHECK(margen_css_style_declaration_set_property(inline_note_style, margen_str_from_cstr("font-weight"), margen_str_from_cstr("bold"), (margen_str) { NULL, 0 }));
    margen_css_style_declaration_release(inline_note_style);
    margen_node* appended = NULL; /* append_child gives the node back; it is a new reference to release */
    CHECK(margen_node_append_child(margen_element_as_node(card), margen_element_as_node(note), &appended));
    margen_node_release(appended);
    child_tags(card, line, sizeof line);
    expect_text("children after appending", line, "H1, P, A, P");
    margen_css_style_declaration* note_style = computed_style(window, note);
    expect_style("new paragraph font-weight", note_style, "font-weight", "700");
    margen_css_style_declaration_release(note_style);

    /* Remove an element: it leaves the document and query_selector no longer finds it. */
    margen_element* link = select_in(card, "a");
    CHECK(margen_element_remove(link));
    child_tags(card, line, sizeof line);
    expect_text("children after removing the link", line, "H1, P, P");
    margen_element* gone = NULL;
    CHECK(margen_element_query_selector(card, margen_str_from_cstr("a"), &gone));
    if (gone)
        die("the link is gone");

    margen_element_release(link);
    margen_element_release(note);
    margen_element_release(heading);
    margen_css_style_declaration_release(style);
    margen_element_release(card);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
