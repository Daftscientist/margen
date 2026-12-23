# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Element, Window

html = "<html lang=en><h1>Hi</h1>"
window = Window(html=html)
root = window.document.first_child
page = Element.downcast(root)

page.class_list.add("dark")
page.set_attribute("lang", "fr")

print(page.tag_name)
print(page.class_list.value)
print(page.get_attribute("lang"))
