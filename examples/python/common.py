# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

"""What the Python examples share: the page they all read, and the little functions that check what they print.

None of it is Margen's API; the examples are the part to copy. The labels are the same in every language's examples, so
that their output can be compared.
"""

import margen

# The page every example reads. Nothing is fetched: the style sheet is inside the page.
PAGE = """<!doctype html>
<title>Ada Lovelace</title>
<style>
  .card { color: rebeccapurple; width: 50vw }
  .card.active { color: tomato }
  @media (prefers-color-scheme: dark) { .card { color: white } }
  h1 { font-size: 2em; margin-left: 1em }
  a { color: inherit }
</style>
<article class="card" id="profile">
  <h1>Ada Lovelace</h1>
  <p>Mathematician and <em>first programmer</em>.</p>
  <a href="ada">Profile</a>
</article>"""


def open_page(**settings):
    """A window on the page. `settings` are more arguments of `margen.Window`, such as `engines`."""
    return margen.Window(html=PAGE, base_url="https://example.com/users/", width=800, height=600, **settings)


def expect(label, actual, expected):
    """Prints `label: actual` and stops the program if it is not what the example says it should be."""
    print(f"{label}: {actual}")
    assert actual == expected, f"{label}: expected {expected!r}"


def child_tags(parent):
    """The tag names of an element's children, as "H1, P, A"."""
    return ", ".join(child.tag_name for child in parent.children)
