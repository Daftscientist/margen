---
title: Quickstart
group: Start
order: 2
summary: Open a page, change it and read its style.
short: A small program that opens a page, changes it and prints the colour that wins.
---

First, [build Margen once](install.md).

Save this as `quickstart.js` and run it with `bun quickstart.js`.

{{program quickstart}}

## What happened

- {{Window.constructor as new Window}} read your HTML, as a browser does.
- {{Document.querySelector}} found the heading.
- {{Element.classList}} gave it a class, and the CSS rule for that class began to apply.
- `new Style()` turned on styles. [Leave it out](../windows.md) when you only read or change a page.
- {{Window.getComputedStyle}} told you the colour that won.

The page lives in memory. Nothing opens on your screen.
