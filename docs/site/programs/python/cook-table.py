# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Window

prices = {"Lemon": "0.40", "Plum & lime": "0.30"}

table = Window(html="<table></table>").document.query_selector("table")
for name, price in prices.items():
    row = table.insert_row()
    row.insert_cell().text_content = name
    row.insert_cell().text_content = price

print(table.outer_html)
