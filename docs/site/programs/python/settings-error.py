# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

import margen

try:
    margen.Window(color_scheme="sepia")
except TypeError as error:
    print(type(error).__name__, isinstance(error, margen.DOMException))
