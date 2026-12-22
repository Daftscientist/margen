# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Window

xml = "<feed><entry><title>Lemons are back</title></entry></feed>"
node = Window(html=xml, content_type="application/xml").document.first_child

path = []
while node is not None:
    path.append(node.node_name)
    node = node.first_child

print(" > ".join(path))
