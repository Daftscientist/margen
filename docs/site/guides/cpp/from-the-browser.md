---
title: Coming from the browser
group: C++ and Margen
order: 3
summary: The web names you know, and their C++ names.
short: The names are the web's, written with underscores. Properties are functions.
---

{{names}}

## What else changes

- Setting a property is a `set_` function.
- `null` is an empty `std::optional`, and errors are exceptions.
- `Event::create("click")` takes the place of `new Event("click")`.
- `HTMLInputElement::downcast(element)` gets at the members of one kind of element.
- There is no `document` out of nowhere. It belongs to a window.
