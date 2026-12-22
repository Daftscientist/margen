/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * Parse HTML and read the document with the web's DOM.
 *
 * A window is the one object you create: it parses the page you give it, as a browser would, and from there on
 * everything is the standard DOM, as C functions named margen_<interface>_<member>.
 *
 * The rules of C: every function that can fail returns a margen_status (CHECK stops on one); every object you are
 * given is yours to release; every string you are given is yours to free with margen_string_free. A string argument is
 * a margen_str, a pointer and a length that the call only borrows.
 *
 * Build and run: sh examples/c/run.sh LIBRARY
 */
#include "common.h"

int main(void)
{
    /* The content, the settings of a browser window and, here, no engines: the document is only parsed. */
    margen_window* window = open_page(false, false);
    margen_document* document = margen_window_document(window);

    char line[128];
    snprintf(line, sizeof line, "%u x %u", margen_window_inner_width(window), margen_window_inner_height(window));
    expect_text("viewport", line, "800 x 600");

    /* query_selector gives NULL, with no error, when nothing matches; it fails only for a selector that is not valid. */
    margen_element* title = NULL;
    CHECK(margen_document_query_selector(document, margen_str_from_cstr("title"), &title));
    expect_text_content("title", required(title, "the title"), "Ada Lovelace");

    margen_element* card = NULL;
    CHECK(margen_document_query_selector(document, margen_str_from_cstr(".card"), &card));
    required(card, "the card");
    margen_string tag = margen_element_tag_name(card);
    margen_string id = margen_element_id(card);
    margen_string class_name = margen_element_class_name(card);
    snprintf(line, sizeof line, "<%.*s> id=%.*s class=%.*s", (int)tag.len, tag.data, (int)id.len, id.data, (int)class_name.len, class_name.data);
    margen_string_free(tag);
    margen_string_free(id);
    margen_string_free(class_name);
    expect_text("card", line, "<ARTICLE> id=profile class=card");

    /* Elements are searched like documents are, and text_content joins the text of everything inside. */
    margen_element* heading = select_in(card, "h1");
    expect_text_content("heading", heading, "Ada Lovelace");
    margen_element* paragraph = select_in(card, "p");
    expect_text_content("paragraph", paragraph, "Mathematician and first programmer.");

    /* An attribute is what the page says; the href property is what the page means, resolved against the base URL. */
    margen_element* link = select_in(card, "a");
    expect_text_content("link text", link, "Profile");
    margen_string href_attribute;
    CHECK(margen_element_get_attribute(link, margen_str_from_cstr("href"), &href_attribute)); /* data is NULL when absent */
    expect("link attribute href", href_attribute, "ada");
    /* href belongs to the <a> element's own interface, so the element is viewed as one first (NULL if it is not one). A
       downcast gives the same object and does not change its reference count: do not release it. */
    margen_html_anchor_element* anchor = margen_html_anchor_element_downcast(margen_element_as_event_target(link));
    if (!anchor)
        die("an <a> element is an HTMLAnchorElement");
    expect("link property href", margen_html_anchor_element_href(anchor), "https://example.com/users/ada");

    child_tags(card, line, sizeof line);
    expect_text("children of the card", line, "H1, P, A");

    /* Release what you were given, in any order. */
    margen_element_release(link);
    margen_element_release(paragraph);
    margen_element_release(heading);
    margen_element_release(card);
    margen_element_release(title);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
