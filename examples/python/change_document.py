# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

"""Change the document and its styles through the web API, and see the result.

The document is live. A computed style you hold follows every change to the document, so reading it again shows what the
change did to the cascade, without asking the window anything.

Run it with `sh examples/python/run.sh LIBRARY`.
"""

from margen.cssstyle import Style

from common import child_tags, expect, open_page

window = open_page(engines=[Style()])
document = window.document
card = document.query_selector(".card")

# Take the card's computed style once. It is live, so it shows the card as it is whenever it is read.
style = window.get_computed_style(card)


def state():
    return f"class={card.class_name} color={style.color}"


expect("before", state(), "class=card color=rgb(102, 51, 153)")

# Change the document: a class turns on the .card.active rule.
card.class_list.add("active")
expect("after class_list.add", state(), "class=card active color=rgb(255, 99, 71)")

# Change a style: an element's style is a CSSStyleDeclaration over its style attribute, and an inline style beats the
# style sheet's rules. Removing the property gives the sheet's rule back. `card.style.color = "teal"` does the same.
card.style.set_property("color", "teal")
expect("after style.set_property", state(), "class=card active color=rgb(0, 128, 128)")
card.style.remove_property("color")
expect("after style.remove_property", state(), "class=card active color=rgb(255, 99, 71)")

# Change text.
heading = card.query_selector("h1")
heading.text_content = "Ada, Countess of Lovelace"
expect("heading", heading.text_content, "Ada, Countess of Lovelace")

# Add an element: create it, give it text and a style, and append it to the card.
note = document.create_element("p")
note.text_content = "Wrote the first program."
note.style.font_weight = "bold"
card.append_child(note)
expect("children after appending", child_tags(card), "H1, P, A, P")
expect("new paragraph font-weight", window.get_computed_style(note).font_weight, "700")

# Remove an element: it leaves the document and query_selector no longer finds it.
card.query_selector("a").remove()
expect("children after removing the link", child_tags(card), "H1, P, P")
assert card.query_selector("a") is None, "the link is gone"
