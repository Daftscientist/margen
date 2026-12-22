# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

"""Change the document through the web API, and see the result.

The window starts without content: the document is empty, and the program builds it with `create_element`,
`set_attribute`, `class_list` and `append_child`.

The Python package binds a first part of the DOM so far (`docs/EXAMPLES.md`, "What the examples cannot do yet"): there
is no `text_content`, `query_selector` or `get_computed_style` yet, so this example builds a card from nothing instead of
changing the page the Rust, C and C++ examples read, and cannot show a style following a change.

Run it with `sh examples/python/run.sh LIBRARY`.
"""

import margen

from common import expect

window = margen.Window()
document = window.document
expect("a document with no content", document.has_child_nodes(), False)

# Create elements. A document made by `Window()` is an HTML document, so tag names read back in upper case.
card = document.create_element("article")
card.id = "profile"
card.class_list.add("card")
card.set_attribute("data-state", "new")
heading = document.create_element("h1")
heading.id = "name"

# Change the document: a node is appended to a parent, and a class is added to the list already there.
document.append_child(card)
card.append_child(heading)
card.class_list.add("active", "wide")
card.set_attribute("data-state", "ready")

expect("card", f"<{card.tag_name}> id={card.id} class={card.class_list.value}", "<ARTICLE> id=profile class=card active wide")
expect("data-state, set twice", card.get_attribute("data-state"), "ready")
expect("the document's first node", document.first_child.node_name, "ARTICLE")
expect("the card's first child", card.first_child.node_name, "H1")
expect("the heading's id", margen.Element.downcast(card.first_child).id, "name")
