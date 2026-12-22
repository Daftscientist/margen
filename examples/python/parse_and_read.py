# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

"""Parse HTML and read the document with the web's DOM.

A `Window` is the one object you create: it parses the page you give it, as a browser would, and from there on
everything is the standard DOM with the web's names in Python's spelling (`firstChild` is `first_child`).

The Python package binds a first part of the DOM so far (`docs/EXAMPLES.md`, "What the examples cannot do yet"): there
is no `query_selector` or `text_content` in it yet, so this example reads the parsed tree by walking `first_child`
from the document down, instead of searching it as the Rust, C and C++ examples do.

Run it with `sh examples/python/run.sh LIBRARY`.
"""

import margen

from common import expect

# A page whose first node is the <html> element, so that the walk below starts on an element.
PAGE = (
    '<html id="root" lang="en" class="page dark">'
    "<head><title>Ada Lovelace</title></head>"
    '<body><article class="card" id="profile"><h1>Ada Lovelace</h1></article></body>'
    "</html>"
)

# The content, the settings of a browser window and, here, no engines: the document is only parsed.
window = margen.Window(html=PAGE, base_url="https://example.com/users/", width=800, height=600)
document = window.document
expect("viewport", f"{window.inner_width} x {window.inner_height}", "800 x 600")

# Every node has a `node_name`; an element has more. `downcast` views a node as an element, and gives `None` for
# any other kind of node.
root = margen.Element.downcast(document.first_child)
expect("the document's first node", f"<{root.tag_name}> id={root.id} lang={root.get_attribute('lang')}", "<HTML> id=root lang=en")

# An attribute that is not there is `None`, not an error.
expect("an attribute the page does not have", root.get_attribute("dir"), None)

# `class_list` is a live `DOMTokenList`.
expect("classes of the root", f"{root.class_list.value} ({root.class_list.length})", "page dark (2)")

# Walk down the first child of each node: html, its <head>, the <title>, and the text inside it.
names = []
node = root
while node is not None:
    names.append(node.node_name)
    node = node.first_child
expect("first-child chain", " > ".join(names), "HTML > HEAD > TITLE > #text")
expect("the text node has no children", root.first_child.first_child.first_child.has_child_nodes(), False)
