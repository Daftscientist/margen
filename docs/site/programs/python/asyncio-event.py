# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

import asyncio
from margen import Window

async def main():
    button = Window().document.create_element("button")
    clicked = asyncio.get_running_loop().create_future()

    button.add_event_listener("click", lambda event: clicked.set_result(event.type))
    asyncio.get_running_loop().call_later(0.01, button.click)

    print("waiting")
    print(await clicked)

asyncio.run(main())
