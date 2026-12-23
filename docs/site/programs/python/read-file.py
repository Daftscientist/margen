# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from pathlib import Path
from margen import Window

html = Path("invoice.html").read_text()
window = Window(html=html, base_url="https://example.com/invoices/")

for price in window.document.query_selector_all(".price"):
    print(price.text_content)
