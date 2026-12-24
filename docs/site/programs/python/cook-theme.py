# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Window

def themed(html, theme):
    """The page, with its theme set on the root element."""
    document = Window(html=html, color_scheme=theme).document
    document.document_element.dataset["theme"] = theme
    return document.document_element.outer_html

for theme in ("light", "dark"):
    print(themed("<h1>Hello</h1>", theme))
