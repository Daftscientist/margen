# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Element, Window

def themed(html, theme):
    """The page, with its theme set on the root element."""
    window = Window(html=html, color_scheme=theme)
    page = Element.downcast(window.document.first_child)
    page.class_list.add(f"theme-{theme}")
    page.set_attribute("data-theme", theme)
    return page

for theme in ("light", "dark"):
    page = themed("<html class=docs><h1>Hello</h1></html>", theme)
    print(page.class_list.value, page.get_attribute("data-theme"))
