# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Load, Window
from margen.loader import Controls, Limits, Response, Rule


def answer(request):
    return Response(200, {"Content-Type": "text/css"}, "h1 { color: seagreen }")


controls = Controls(
    answer,
    allow=[Rule(host="*.example.com")],
    limits=Limits(requests=50, page_timeout=10),
)
html = """<link rel=stylesheet href="https://cdn.example.com/theme.css">
<link rel=stylesheet href="https://ads.example.org/ad.css">"""
Window(html=html, engines=[Load(controls)]).loaded()

for entry in controls.log:
    print(entry.url, "loaded" if entry.loaded else entry.error_kind)
