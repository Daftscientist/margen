# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

import margen

document = margen.Window(html="<ul><li>Lemon</li></ul>").document

try:
    document.query_selector("li[")
except margen.DOMSyntaxError as error:
    print(error.name, error.code)

fruit = document.query_selector("ul")
try:
    fruit.first_child.append(fruit)
except margen.DOMException as error:
    print(error.name)
