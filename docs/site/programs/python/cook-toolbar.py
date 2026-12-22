# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Element, Event, EventInit, EventListener, Window

document = Window().document
toolbar = document.create_element("nav")
log = []

for name in ("open", "save", "print"):
    button = document.create_element("button")
    button.id = name
    button.add_event_listener("click", EventListener(
        lambda event: log.append(Element.downcast(event.current_target).id)))
    toolbar.append_child(button)
    button.dispatch_event(Event("click", EventInit(bubbles=True)))

print(" > ".join(log))
