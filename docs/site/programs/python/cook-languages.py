# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from margen import Window

names = ["invoice.html", "shop.html"]

with ThreadPoolExecutor() as pool:                      # reads files in parallel
    pages = list(pool.map(lambda name: Path(name).read_text(), names))

for name, html in zip(names, pages):                    # one thread uses the engine
    document = Window(html=html).document
    print(name, document.document_element.lang, document.query_selector("h1").text_content)
