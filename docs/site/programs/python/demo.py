# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

import subprocess

from margen import Window

html = open("shop.html").read()

def sell_out(event):
    event.target.class_list.add("sold")

# [step open]
window = Window(html=html)
# [step draw]
subprocess.run(["html-to-png", "--scale", "2", "shop.html", "shop.png"])
# [step add]
lemon = window.document.create_element("button")
# [step tap]
lemon.add_event_listener("click", sell_out)
# [step end]

lemon.id = "lemon"
window.document.body.append(lemon)
lemon.click()
print(lemon.id, lemon.class_name)
