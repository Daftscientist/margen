---
title: Quickstart
group: Start
order: 2
summary: Open a page, change it and read it back.
short: A few lines that open a page, change it and print the result.
---

First, [build Margen once](install.md).

Save this as `quickstart.js` and run it with `bun quickstart.js`.

{{program quickstart}}

## What happened

- {{Window.constructor as new Window}} read your HTML, as a browser does.
- {{Node.firstChild}} gave a `Node`, here `<html>`. JavaScript cannot see that it is an `Element`, so [`Element.downcast`](read.md#get-to-an-element) checks. For text it gives `null`.
- {{Element.classList}} and {{Element.setAttribute}} changed the page.

The page lives in memory. Nothing opens on your screen.

You cannot reach what is inside `<body>` yet. [Read a page](read.md) says what works instead.
