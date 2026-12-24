# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Window
from margen.cssstyle import Style

html = "<style>.sale { color: red }</style><p>Lemon</p>"
window = Window(html=html, engines=[Style()])
p = window.document.query_selector("p")
style = window.get_computed_style(p)
print(style.color)

p.class_list.add("sale")
print(style.color)

p.style.color = "blue"
print(style.color)
