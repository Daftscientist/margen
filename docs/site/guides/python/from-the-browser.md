---
title: Coming from the browser
group: Python and Margen
order: 3
summary: The web names you know, and their Python names.
short: The names are the web's, written with underscores. Properties stay properties.
---

{{names}}

## What else changes

- Wrap a function in {{EventListener}} before you add it.
- {{Event.constructor as Event("click", EventInit(bubbles=True))}} replaces the object in braces.
- {{Element.downcast as Element.downcast(node)}} turns a node into an element.
- `None` takes the place of `null`.
- There is no `document` out of nowhere. It belongs to a window.
