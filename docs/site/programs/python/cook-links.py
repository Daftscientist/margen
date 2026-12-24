# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Window

html = "<a href=/fruit>Fruit</a> <a href=lemon>Lemon</a> <a>No link</a>"
window = Window(html=html, base_url="https://example.com/shop/")

for link in window.document.query_selector_all("a[href]"):
    print(link.href)
