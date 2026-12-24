---
title: Coming from the browser
group: Rust and Margen
order: 2
summary: The web names you know, and their Rust names.
short: The names are the web's, in Rust's spelling. Properties are methods.
---

{{names}}

## What else changes

- Setting a property is a `set_` method.
- `null` is `None`, and a thrown error is an `Err`.
- Options you leave out are `None`.
- `HtmlInputElement::downcast(&element)` gets at the members of one kind of element.
- There is no `document` out of nowhere. It belongs to a window.
