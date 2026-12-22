---
title: Quickstart
group: Start
order: 2
summary: Open a page, change it and read it back.
short: A few lines of Python that open a page, change it and print the result.
---

Save this as `quickstart.py` and run it with `python3 quickstart.py`.

{{program quickstart}}

## What happened

- `Window` read your HTML, as a browser does.
- `first_child` gave the `<html>` element. `Element.downcast` lets you use it as an element.
- `class_list` and `set_attribute` changed the page.

The page lives in memory. Nothing opens on your screen.

## Next

- [Read a page](read.md)
- [Change a page](change.md)
- [Listen to events](events.md)
