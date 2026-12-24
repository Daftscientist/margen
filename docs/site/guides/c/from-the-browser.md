---
title: Coming from the browser
group: C and Margen
order: 3
summary: The web names you know, and their C names.
short: Every name starts with `margen_` and the kind of object. The object is the first argument.
---

{{names}}

## What else changes

- Setting a property is a `_set_` function.
- `null` is `NULL`, and errors are status codes.
- Results come back through a pointer when the call can fail.
- You release what you get. [Who owns what](ownership.md) has the rules.
