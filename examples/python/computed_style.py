# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

"""Read computed styles: what a browser's `getComputedStyle` gives, after the cascade.

List the `Style` engine when you make the window. Every CSS property is an attribute of the result (`style.font_size`), and
`get_property_value("--name")` reads any property by its CSS name.

Run it with `sh examples/python/run.sh LIBRARY`.
"""

from margen.cssstyle import Style

from common import expect, open_page

window = open_page(engines=[Style()])
card = window.document.query_selector(".card")

# A computed style is a CSSStyleDeclaration; values come back as the web serializes them.
style = window.get_computed_style(card)
expect("card color", style.color, "rgb(102, 51, 153)")
expect("card display", style.display, "block")
# 50vw is half of the 800 pixel wide window.
expect("card width", style.width, "400px")

# 2em is twice the 16 pixel default font size, and 1em of the margin is the heading's own font size.
style = window.get_computed_style(card.query_selector("h1"))
expect("heading font-size", style.font_size, "32px")
expect("heading margin-left", style.margin_left, "32px")

# color: inherit takes the card's colour.
expect("link color", window.get_computed_style(card.query_selector("a")).color, "rgb(102, 51, 153)")

# The window's settings take part in the cascade: the media query matches a window that prefers a dark scheme.
dark = open_page(engines=[Style()], color_scheme="dark")
expect("card color in a dark window", dark.get_computed_style(dark.document.query_selector(".card")).color, "rgb(255, 255, 255)")
