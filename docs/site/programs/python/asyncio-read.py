# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

import asyncio
from pathlib import Path
from margen import Element, Window

async def language(name):
    html = await asyncio.to_thread(Path(name).read_text)
    window = Window(html=html)
    return Element.downcast(window.document.first_child).get_attribute("lang")

async def main():
    names = ["invoice.html", "shop.html"]
    print(await asyncio.gather(*map(language, names)))

asyncio.run(main())
