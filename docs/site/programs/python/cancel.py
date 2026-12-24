# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Event, Window

form = Window(html="<form></form>").document.query_selector("form")
form.add_event_listener("submit", lambda event: event.prevent_default())

allowed = form.dispatch_event(Event("submit", cancelable=True))
print("submit allowed:", allowed)
