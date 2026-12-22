# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

import weakref
from margen import Element, Event, EventListener, Window

document = Window().document
button = document.create_element("button")
document.append_child(button)

print(document.first_child is button, document.first_child == button)

shared = weakref.ref(button)
button.add_event_listener("click", EventListener(lambda event: shared().class_list.add("used")))
button.dispatch_event(Event("click"))
print(button.class_list.value)
