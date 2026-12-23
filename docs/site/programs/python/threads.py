# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from concurrent.futures import ThreadPoolExecutor
from margen import Window

document = Window(html="<ul></ul>").document
basket = document.query_selector("ul")

def make_item(name):
    item = document.create_element("li")
    item.text_content = name
    return item

with ThreadPoolExecutor() as pool:
    basket.append(*pool.map(make_item, ["Lemon", "Plum"]))

print(basket.inner_html)
