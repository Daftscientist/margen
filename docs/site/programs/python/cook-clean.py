# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Window

comment = "<p onclick=steal()>Nice <b>lemons</b><script>steal()</script></p>"
body = Window(html=comment).document.body

for element in body.query_selector_all("script, style, iframe"):
    element.remove()
for element in body.query_selector_all("*"):
    for name in ("onclick", "onload", "onerror", "style"):
        element.remove_attribute(name)

print(body.inner_html)
