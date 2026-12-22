# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Window

pages = {
    "ready.xml": "<report><total>12</total></report>",
    "blank.xml": "<report/>",
}

for name, xml in pages.items():
    document = Window(html=xml, content_type="application/xml").document
    report = document.first_child
    print(name, "ok" if report.has_child_nodes() else "is empty")
