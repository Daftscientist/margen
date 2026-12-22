# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Window

window = Window()

def fill(document):
    basket = document.create_element("ul")
    for number in range(1000):
        item = document.create_element("li")
        item.id = f"fruit-{number}"
        basket.append_child(item)
    return item

print(window.batch(fill).id)
