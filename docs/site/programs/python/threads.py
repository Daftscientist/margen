# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from concurrent.futures import ThreadPoolExecutor
from margen import Window

document = Window().document
basket = document.create_element("ul")

def make_item(name):
    item = document.create_element("li")
    item.id = name
    return item

with ThreadPoolExecutor() as pool:
    for item in pool.map(make_item, ["lemon", "plum"]):
        basket.append_child(item)
        print(item.id)
