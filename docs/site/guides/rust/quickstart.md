---
title: Quickstart
group: Start
order: 2
summary: Open a page, change it and read its style.
short: A small program that opens a page, changes it and prints the colour that wins.
---

Put this in `src/main.rs` and run `cargo run`.

{{program quickstart}}

## What happened

- `Window::new` read your HTML, as a browser does.
- `query_selector` found the heading.
- `class_list` gave it a class, and the CSS rule for that class began to apply.
- `Engine::Style` turned on styles. [Leave it out](../windows.md) when you only read or change a page.
- `get_computed_style` told you the colour that won.

The page lives in memory. Nothing opens on your screen.

## Next

- [Find elements](find.md)
- [Measure a page](measure.md)
- [Make a picture](pictures.md)
