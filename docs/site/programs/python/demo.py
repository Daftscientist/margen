# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

import subprocess

from margen import Element, Event, EventListener, Window

html = open("shop.html").read()

def sell_out(event):
    Element.downcast(event.current_target).class_list.add("sold")

# [step open]
window = Window(html=html)
# [step draw]
subprocess.run(["html-to-png", "--scale", "2", "shop.html", "shop.png"])
# [step add]
lemon = window.document.create_element("button")
# [step tap]
lemon.add_event_listener("click", EventListener(sell_out))
# [step end]

lemon.id = "lemon"
window.document.first_child.append_child(lemon)
lemon.dispatch_event(Event("click"))
print(lemon.id, lemon.class_list.value)
