# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Event, EventListener, Window

button = Window().document.create_element("button")
button.id = "save"

def on_click(event):
    print("clicked", event.type_)

button.add_event_listener("click", EventListener(on_click))
button.dispatch_event(Event("click"))
