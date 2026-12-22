# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

import asyncio
import margen

async def main():
    # One call.
    document = margen.Window().document
    page = await document.create_element_async("main")
    await page.set_attribute_async("lang", "en")

    # Several calls, or a long one, in a function of your own.
    window = await margen.run_async(lambda: margen.Window(html="<html lang=fr>"))
    title = margen.Element.downcast(window.document.first_child)
    print(page.get_attribute("lang"), title.get_attribute("lang"))

asyncio.run(main())
