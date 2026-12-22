# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

import margen

document = margen.Window().document

try:
    document.create_element("not a name")
except margen.InvalidCharacterError as error:
    print(error.name, error.code)

card = document.create_element("article")
title = document.create_element("h2")
card.append_child(title)

try:
    title.append_child(card)
except margen.DomException as error:
    print(error.name)
