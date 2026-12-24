---
title: Coming from the browser
group: Python and Margen
order: 3
summary: The web names you know, and their Python names.
short: The names are the web's, written with underscores. Properties stay properties.
---

{{names}}

## What else changes

- {{Event.constructor as Event("click", bubbles=True)}} replaces the object in braces. {{EventTarget.addEventListener}} takes a dictionary: `{"once": True}`.
- A list is a Python sequence: loop over it, index it, slice it.
- {{Range.constructor as Range(document)}} and its like take the document first, because there may be many.
- `None` takes the place of `null`.
- There is no `document` out of nowhere. It belongs to a window.
