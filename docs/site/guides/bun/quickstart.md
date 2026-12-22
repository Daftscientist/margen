---
title: Quickstart
group: Start
order: 2
summary: Open a page, change it and read it back.
short: A few lines that open a page, change it and print the result.
---

Save this as `quickstart.js` and run it with `bun quickstart.js`.

{{program quickstart}}

## What happened

- `new Window` read your HTML, as a browser does.
- `firstChild` gave the `<html>` element. `Element.downcast` lets you use it as an element.
- `classList` and `setAttribute` changed the page.

The page lives in memory. Nothing opens on your screen.

## Next

- [Read a page](read.md)
- [Change a page](change.md)
- [Listen to events](events.md)
