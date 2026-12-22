# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Element, Event, EventInit, EventListener, Window

document = Window().document
form = document.create_element("form")
button = document.create_element("button")
form.append_child(button)

def on_click(event):
    print("heard by", Element.downcast(event.current_target).tag_name)

form.add_event_listener("click", EventListener(on_click))

button.dispatch_event(Event("click", EventInit(bubbles=True)))
button.dispatch_event(Event("click"))
print("done")
