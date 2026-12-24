# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from pathlib import Path
from margen import Window
from margen.cssstyle import Style

html = "<link rel=stylesheet href=theme.css><h1>Hello</h1>"
window = Window(html=html, engines=[Style()])
document = window.document

for link in document.query_selector_all("link[rel=stylesheet]"):
    style = document.create_element("style")
    style.text_content = Path(link.get_attribute("href")).read_text()
    link.replace_with(style)

print(window.get_computed_style(document.query_selector("h1")).color)
