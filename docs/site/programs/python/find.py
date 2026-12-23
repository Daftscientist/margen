# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Window

document = Window(html="""
<ul id=basket>
  <li class=fruit>Lemon</li>
  <li class=fruit>Plum</li>
  <li>Bread</li>
</ul>""").document

first = document.query_selector(".fruit")
print(first.text_content)

for item in document.query_selector_all("#basket .fruit"):
    print("-", item.text_content)

print(first.closest("ul").id)
print(document.query_selector("table"))
