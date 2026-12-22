# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Element, Window

document = Window().document

card = document.create_element("article")
card.id = "ada"
card.class_list.add("card", "wide")

card.append_child(document.create_element("h2"))
document.append_child(card)

root = Element.downcast(document.first_child)
print(root.tag_name, root.id, root.class_list.value)
print(root.first_child.node_name)
