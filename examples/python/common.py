# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

"""What the Python examples share: the little function that checks what they print.

None of it is Margen's API; the examples are the part to copy.
"""


def expect(label, actual, expected):
    """Prints `label: actual` and stops the program if it is not what the example says it should be."""
    print(f"{label}: {actual}")
    assert actual == expected, f"{label}: expected {expected!r}"
