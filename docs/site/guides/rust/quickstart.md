---
title: Quickstart
group: Start
order: 2
summary: Open a page, change it and read its style.
short: A small program that opens a page, changes it and prints the colour that wins.
---

First, [build Margen once](install.md).

Put this in `src/main.rs` and run `cargo run`.

{{program quickstart as src/main.rs}}

## What happened

- {{Window.constructor}} read your HTML, as a browser does.
- {{Document.querySelector}} found the heading.
- {{Element.classList}} gave it a class, and the CSS rule for that class began to apply.
- `Engine::Style` turned on styles. [Leave it out](../windows.md) when you only read or change a page.
- {{Window.getComputedStyle}} told you the colour that won.

The page lives in memory. Nothing opens on your screen.
