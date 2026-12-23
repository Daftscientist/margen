# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from typing import Optional

from margen import Document, Element, Node, Window

def name_of(node: Optional[Node]) -> str:
    if node is None:
        return "nothing"
    element = Element.downcast(node)
    if element is None:
        return "not an element"
    return element.tag_name

document = Window(html="<h1>Fruit stand</h1>").document
print(name_of(document.first_child))
print(name_of(document))
print(name_of(Document(document).first_child))
