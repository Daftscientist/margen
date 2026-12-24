# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

import csv
import sys

from margen import Window

document = Window(html="""
<table>
  <tr><th>Fruit<th>Price
  <tr><td>Lemon<td>0.40
  <tr><td>Plum, ripe<td>0.30
</table>""").document

writer = csv.writer(sys.stdout, lineterminator="\n")
for row in document.query_selector("table").rows:
    writer.writerow(cell.text_content.strip() for cell in row.cells)
