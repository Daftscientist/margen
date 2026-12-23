# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Window

document = Window(html="<nav><button>Open</button><button>Save</button></nav>").document
log = []

document.query_selector("nav").add_event_listener(
    "click", lambda event: log.append(event.target.text_content))

for button in document.query_selector_all("button"):
    button.click()

print(" > ".join(log))
