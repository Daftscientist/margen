# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

import asyncio
import margen

async def main():
    # One call.
    document = margen.Window(html="<h1>Lemons</h1>").document
    title = await document.query_selector_async("h1")
    print(title.text_content)

    # Several calls, or a long one, in a function of your own.
    window = await margen.run_async(lambda: margen.Window(html="<h1>Plums</h1>"))
    print(window.document.query_selector("h1").text_content)

asyncio.run(main())
