# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from pathlib import Path
from margen import Load, Window
from margen.cssstyle import Style
from margen.loader import Response

SITE = "https://example.com/"
FILES = {"theme.css": "text/css"}


def answer(request):
    name = request.url.removeprefix(SITE)
    if name not in FILES:
        return Response(404)
    return Response(200, {"Content-Type": FILES[name]}, Path(name).read_bytes())


html = "<link rel=stylesheet href=theme.css><h1>Hello</h1>"
window = Window(html=html, base_url=SITE, engines=[Style(), Load(answer)])
window.loaded()

title = window.document.query_selector("h1")
print(window.get_computed_style(title).color)
