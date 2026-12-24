# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

import sys
from margen import Window

button = Window().document.create_element("button")
sys.unraisablehook = lambda problem: print("caught:", problem.exc_value)

def broken(event):
    raise RuntimeError("out of lemons")

button.add_event_listener("click", broken)
button.add_event_listener("click", lambda event: print("still runs"))
button.click()
