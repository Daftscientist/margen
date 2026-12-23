# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from typing import Optional

from margen import Document, HTMLAnchorElement, Window

def address(document: Document, selector: str) -> Optional[str]:
    link = document.query_selector(selector)
    if isinstance(link, HTMLAnchorElement):
        return link.href
    return None

document = Window(html="<a href=https://example.com/>Shop</a>").document
print(address(document, "a"))
print(address(document, "nav a"))
