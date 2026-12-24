# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

"""Handle errors.

A failing call raises the web's error: `margen.DOMException` is the base class, with a subclass per name
(`margen.InvalidCharacterError`), the legacy `code`, the web's `name` and a `message` that says what went wrong. The
web's `TypeError` is also Python's `TypeError`, so `except TypeError` catches it. Nothing that is merely absent is an
error: a selector with no match gives `None`.

Run it with `sh examples/python/run.sh LIBRARY`.
"""

import margen
from margen.boxlayout import Layout

from common import expect, open_page


def error_name(call):
    """The name of the error a call raises; a call that does not fail is a mistake in this example."""
    try:
        call()
    except margen.DOMException as error:
        return error.name
    raise AssertionError("the call was expected to fail")


window = open_page()   # no engines: no computed styles
document = window.document
card = document.query_selector(".card")
heading = card.query_selector("h1")

# Absent is not an error.
expect('query_selector(".missing")', "no match, no error" if document.query_selector(".missing") is None else "found", "no match, no error")

# These are errors, each with the name a browser gives it.
expect('query_selector("!!")', error_name(lambda: document.query_selector("!!")), "SyntaxError")
expect('create_element("not a name")', error_name(lambda: document.create_element("not a name")), "InvalidCharacterError")
expect("appending the card to its own heading", error_name(lambda: heading.append_child(card)), "HierarchyRequestError")

# A subclass can be caught on its own.
try:
    document.create_element("not a name")
except margen.InvalidCharacterError as error:
    assert error.code == 5, "the legacy code of DOMException"

# The window's engines are checked too. This window runs none, so it has no computed styles; the error names what to add.
try:
    window.get_computed_style(card)
    raise AssertionError("a window without the Style engine has no computed styles")
except margen.NotSupportedError as error:
    expect("get_computed_style without the Style engine", error.name, "NotSupportedError")
    print(f"  the message says: {error.message}")
    assert "MARGEN_ENGINE_STYLE" in error.message, "the message names the engine to add"

# A setting the window refuses is refused when it is made, with the error of the web for it.
try:
    margen.Window(color_scheme="sepia")
    raise AssertionError("there is no such colour scheme")
except TypeError as error:   # Python's own, and still a DOMException
    expect('a colour scheme of "sepia"', error.name, "TypeError")
# Layout works from computed styles, so a window that lists it must list Style too.
expect("the Layout engine without the Style engine", error_name(lambda: margen.Window(engines=[Layout()])), "NotSupportedError")
