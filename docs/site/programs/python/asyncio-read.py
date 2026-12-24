# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

import asyncio
from pathlib import Path
from margen import Window

async def title(name):
    html = await asyncio.to_thread(Path(name).read_text)
    return Window(html=html).document.query_selector("h1").text_content

async def main():
    names = ["invoice.html", "shop.html"]
    print(await asyncio.gather(*map(title, names)))

asyncio.run(main())
