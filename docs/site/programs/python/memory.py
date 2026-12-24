# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

import weakref
from margen import Window

document = Window(html="<button>Buy</button>").document
button = document.query_selector("button")
print(document.query_selector("button") is button)

shared = weakref.ref(button)
button.add_event_listener("click", lambda event: shared().class_list.add("used"))
button.click()
print(button.class_name)
