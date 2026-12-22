# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

import margen

document = margen.Window().document

def is_tag_name(name):
    try:
        document.create_element(name)
        return True
    except margen.InvalidCharacterError:
        return False

for name in ("user-card", "h1", "2-cards", "user card"):
    print(f"{name}: {is_tag_name(name)}")
