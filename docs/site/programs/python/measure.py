# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Window
from margen.boxlayout import Layout
from margen.cssstyle import Style

html = """<!doctype html>
<style>body { margin: 20px } div { width: 50%; padding: 10px; height: 40px }</style>
<div>Lemon</div>"""

window = Window(html=html, width=800, engines=[Style(), Layout()])
div = window.document.query_selector("div")
box = div.get_bounding_client_rect()
print("at", box.x, box.y)
print(box.width, "by", box.height)

div.style.width = "100px"
print("now", div.offset_width, "wide")
