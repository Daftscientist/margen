# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Event, Window

document = Window(html="<form><button>Buy</button></form>").document
button = document.query_selector("button")

def on_order(event):
    print("heard by", event.current_target.tag_name)

document.query_selector("form").add_event_listener("order", on_order)

button.dispatch_event(Event("order", bubbles=True))
button.dispatch_event(Event("order"))
print("done")
