# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Window

window = Window(html="<ul></ul>")

def fill(document):
    basket = document.query_selector("ul")
    for number in range(1000):
        item = document.create_element("li")
        item.text_content = f"Lemon {number}"
        basket.append(item)
    return basket.child_element_count

print(window.batch(fill))
