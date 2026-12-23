# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

"""Handle errors.

A failing call raises the web's error: `margen.DomException` is the base class, with a subclass per name
(`margen.InvalidCharacterError`), the legacy `code`, the web's `name` and a `message` that says what went wrong. The
web's `TypeError` is also Python's `TypeError`, so `except TypeError` catches it. Nothing that is merely absent is an
error: an attribute that is not there is `None`.

Run it with `sh examples/python/run.sh LIBRARY`.
"""

import margen

from common import expect


def error_name(call):
    """The name of the error a call raises; a call that does not fail is a mistake in this example."""
    try:
        call()
    except margen.DomException as error:
        return error.name
    raise AssertionError("the call was expected to fail")


window = margen.Window()
document = window.document
card = document.create_element("article")
heading = document.create_element("h1")
card.append_child(heading)

# Absent is not an error.
expect("get_attribute(\"missing\")", card.get_attribute("missing"), None)

# These are errors, each with the name a browser gives it.
expect("create_element(\"not a name\")", error_name(lambda: document.create_element("not a name")), "InvalidCharacterError")
expect("appending the card to its own heading", error_name(lambda: heading.append_child(card)), "HierarchyRequestError")

# The subclass can be caught on its own, and the base class catches all of them.
try:
    document.create_element("not a name")
except margen.InvalidCharacterError as error:
    expect("an InvalidCharacterError has the legacy code", str(error.code), "5")

# A setting the window refuses is refused when it is made, with the error of the web for it.
expect("a colour scheme of \"sepia\"", error_name(lambda: margen.Window(color_scheme="sepia")), "TypeError")
try:
    margen.Window(color_scheme="sepia")
except TypeError as error:
    expect("Python's own TypeError catches it, and it is still a DomException", str(isinstance(error, margen.DomException)).lower(), "true")
# Layout works from computed styles, so a window that lists it must list Style too.
expect(
    "the Layout engine without the Style engine",
    error_name(lambda: margen.Window(engines=[margen.Layout()])),
    "NotSupportedError",
)
