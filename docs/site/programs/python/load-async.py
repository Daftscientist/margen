# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

import asyncio
from margen import Load, Window
from margen.cssstyle import Style
from margen.loader import Response


async def answer(request):
    await asyncio.sleep(0.01)  # your HTTP client's request
    return Response(200, {"Content-Type": "text/css"}, "h1 { color: seagreen }")


async def main():
    html = "<link rel=stylesheet href=theme.css><h1>Hello</h1>"
    window = Window(html=html, base_url="https://example.com/", engines=[Style(), Load(answer)])
    await window.loaded_async()

    title = window.document.query_selector("h1")
    print(window.get_computed_style(title).color)


asyncio.run(main())
