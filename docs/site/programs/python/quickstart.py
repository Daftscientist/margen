# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Element, Window

window = Window(html="<html lang=en><h1>Hello</h1></html>")
page = Element.downcast(window.document.first_child)

page.class_list.add("dark")
page.set_attribute("data-ready", "yes")

print(page.tag_name, page.get_attribute("lang"))
print(page.class_list.value, page.get_attribute("data-ready"))
