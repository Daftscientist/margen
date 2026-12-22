---
title: Quickstart
group: Start
order: 2
summary: Open a page, change it and read its style.
short: A small program that opens a page, changes it and prints the colour that wins.
---

Save this as `quickstart.cpp` next to your `CMakeLists.txt`. [Install](install.md) has the commands that build and run it.

{{program quickstart}}

## What happened

- `margen::Window` read your HTML, as a browser does.
- `query_selector` found the heading.
- `class_list` gave it a class, and the CSS rule for that class began to apply.
- `Engine::Style` turned on styles. [Leave it out](../windows.md) when you only read or change a page.
- `get_computed_style` told you the colour that won.

The page lives in memory. Nothing opens on your screen, and nothing needs freeing.

## Next

- [Find elements](find.md)
- [Change a page](change.md)
- [Read styles](style.md)
