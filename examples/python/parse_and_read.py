# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

"""Parse HTML and read the document with the web's DOM.

A `Window` is the one object you create: it parses the page you give it, as a browser would, and from there on everything
is the standard DOM with the web's names in Python's spelling (`query_selector`, `text_content`).

Run it with `sh examples/python/run.sh LIBRARY`.
"""

from common import child_tags, expect, open_page

# The content, the settings of a browser window and, here, no engines: the document is only parsed.
window = open_page()
document = window.document
expect("viewport", f"{window.inner_width} x {window.inner_height}", "800 x 600")

# query_selector gives None when nothing matches, and raises only for a selector that is not valid.
expect("title", document.query_selector("title").text_content, "Ada Lovelace")

card = document.query_selector(".card")
expect("card", f"<{card.tag_name}> id={card.id} class={card.class_name}", "<ARTICLE> id=profile class=card")

# Elements are searched like documents are, and text_content joins the text of everything inside.
expect("heading", card.query_selector("h1").text_content, "Ada Lovelace")
expect("paragraph", card.query_selector("p").text_content, "Mathematician and first programmer.")

# An attribute is what the page says; the href property is what the page means, resolved against the base URL. href
# belongs to the <a> element's own interface, and the object is already of that class (margen.HTMLAnchorElement).
link = card.query_selector("a")
expect("link text", link.text_content, "Profile")
expect("link attribute href", link.get_attribute("href"), "ada")
expect("link property href", link.href, "https://example.com/users/ada")

# A list of the DOM is a Python sequence: child_tags (common.py) loops over card.children.
expect("children of the card", child_tags(card), "H1, P, A")
