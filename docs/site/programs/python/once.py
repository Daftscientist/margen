# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Window

button = Window().document.create_element("button")
clicks = []

def on_click(event):
    clicks.append(event.type)

button.add_event_listener("click", on_click, {"once": True})
button.click()
button.click()
print(len(clicks))
