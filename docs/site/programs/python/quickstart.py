# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Window
from margen.cssstyle import Style

html = """
  <style>.on { color: red }</style>
  <h1>Hello</h1>"""
window = Window(html=html, engines=[Style()])

page = window.document
title = page.query_selector("h1")
title.text_content = "Hello from Python"
title.class_list.add("on")

style = window.get_computed_style(title)
print(title.text_content)
print(style.color)
