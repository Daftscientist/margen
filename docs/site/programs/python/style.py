# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Window
from margen.cssstyle import Style

html = """
<style>
  p { color: teal; width: 50vw; margin-left: 2em }
  @media (prefers-color-scheme: dark) { p { color: gold } }
</style>
<p>Lemon</p>"""

for scheme in ("light", "dark"):
    window = Window(html=html, width=800, color_scheme=scheme, engines=[Style()])
    style = window.get_computed_style(window.document.query_selector("p"))
    print(scheme, style.color, style.width, style.margin_left)
