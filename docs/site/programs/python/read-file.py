# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from pathlib import Path
from margen import Element, Window

html = Path("invoice.html").read_text()
window = Window(html=html, base_url="https://example.com/invoices/")

page = Element.downcast(window.document.first_child)
print(page.get_attribute("lang"), page.get_attribute("data-number"))
