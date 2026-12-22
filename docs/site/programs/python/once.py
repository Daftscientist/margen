# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import AddEventListenerOptions, Event, EventListener, Window

button = Window().document.create_element("button")
clicks = []

listener = EventListener(lambda event: clicks.append(event.type_))
button.add_event_listener("click", listener, AddEventListenerOptions(once=True))

button.dispatch_event(Event("click"))
button.dispatch_event(Event("click"))
print(len(clicks))
