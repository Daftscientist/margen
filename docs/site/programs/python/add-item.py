# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Element, Window

html = '<ul class="fruit"><li>Lemon</li></ul>'
document = Window(html=html, content_type="application/xml").document
fruit = Element.downcast(document.first_child)

item = document.create_element("li")
item.set_attribute("data-name", "Plum")
added = Element.downcast(fruit.append_child(item))

print(fruit.class_list.value, added.get_attribute("data-name"))
