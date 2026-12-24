# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import Window

phone = Window(
    html="<h1>Hello</h1>",
    width=390,
    height=844,
    device_pixel_ratio=3,
    color_scheme="dark",
)
print(phone.inner_width, phone.inner_height, phone.device_pixel_ratio)
