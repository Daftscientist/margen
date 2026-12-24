---
title: Who owns what
group: C and Margen
order: 1
summary: The rules for releasing objects and freeing strings.
short: What a function gives you is yours. What you pass in stays yours.
search: memory, free, release, leak, _release, _retain, _free
---

{{program ownership}}

## Four rules

- **An object you got** is a reference. Release it once, with the `_release` function of its kind.
- **A string you got** is freed once, with `margen_string_free`.
- **What you pass in** is borrowed for that call only.
- **A view**, from `_as_` or `_downcast`, is the same reference. Do not release it twice.

## In any order

An element keeps what it needs alive. Release the window first or last, as you like.

## NULL is fine

Releasing `NULL` and freeing an empty string do nothing. That keeps clean-up code short.
