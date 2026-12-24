# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import CSSStyleRule, Window
from margen.cssstyle import Style

html = """
<style>h1 { color: teal } .old { color: red } p a { color: blue }</style>
<h1>Lemons</h1><p>Fresh.</p>"""
document = Window(html=html, engines=[Style()]).document

for rule in document.style_sheets[0].css_rules:
    if isinstance(rule, CSSStyleRule) and not document.query_selector(rule.selector_text):
        print("unused:", rule.selector_text)
