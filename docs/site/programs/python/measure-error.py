# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

import margen

window = margen.Window(
    html="<!doctype html><div style='content-visibility: auto'>Lemon</div>",
    engines=[margen.Style(), margen.Layout()],
)
try:
    window.document.query_selector("div").get_bounding_client_rect()
except margen.NotSupportedError as error:
    print(error)
