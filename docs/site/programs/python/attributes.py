# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Window

button = Window().document.create_element("button")

button.set_attribute("aria-label", "Close")
button.set_attribute("disabled", "")

print(button.get_attribute("aria-label"))
print(repr(button.get_attribute("disabled")))
print(button.get_attribute("title"))
