---
title: Quickstart
group: Start
order: 2
summary: Open a page, change it and read it back.
short: A few lines of Python that open a page, change it and print the result.
---

First, [build Margen once](install.md).

Save this as `quickstart.py` and run it with `python3 quickstart.py`.

{{program quickstart}}

## What happened

- `Window` read your HTML, as a browser does.
- `first_child` gave the first node, `<html>`. `Element.downcast` turned it into an element. Text would have given `None`.
- `class_list` and `set_attribute` changed the page.

The page lives in memory. Nothing opens on your screen.

You cannot reach what is inside `<body>` yet. [Read a page](read.md) says what works instead.
