---
title: Memory
group: Python and Margen
order: 1
summary: How Python's garbage collector and Margen work together.
short: You never free anything. When Python drops the last object, Margen lets go too.
---

{{program memory}}

## What keeps a page alive

The window, and every element you hold. When the last one goes, the page goes.

For now, a page with a `<title>`, or one you searched with {{Document.querySelectorAll}}, stays in memory until your program ends.

## One loop to avoid

A listener lives as long as its element. If the listener's function also holds that element, the two keep each other alive.

Use `event.current_target` inside the function, or a `weakref` as above.

## One element, one object

One element is always the same Python object, so `is` and `==` both work.
