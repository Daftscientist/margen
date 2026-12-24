# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Window

document = Window(html="<ul><li>Lemon</li></ul>").document
fruit = document.query_selector("ul")

plum = document.create_element("li")
plum.text_content = "Plum"
plum.set_attribute("data-price", "0.30")
fruit.append(plum)
print(plum.get_attribute("data-price"))

document.query_selector("li").remove()
print(fruit.outer_html)
