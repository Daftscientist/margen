# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Window

main = Window(html="<main></main>").document.query_selector("main")

main.inner_html = "<h1>Lemons<p>Back in stock"
print(main.inner_html)
