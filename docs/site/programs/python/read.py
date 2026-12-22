# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Element, Window

window = Window(html="<html lang=pt class='docs wide'><p>Olá</p></html>")
page = Element.downcast(window.document.first_child)

print(page.tag_name)
print(page.get_attribute("lang"))
print(page.get_attribute("title"))
print(page.class_list.value, page.class_list.length)
