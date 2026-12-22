---
title: Read styles
group: Tasks
order: 3
summary: Ask which value of a CSS property wins.
short: Open the window with the style engine. Then ask for the computed style of any element.
---

{{program style}}

## Computed values

You get final values. `50vw` in a window 1280 wide is `640px`, and `teal` is `rgb(0, 128, 128)`.

## It stays up to date

Ask once and keep the declaration. It follows every change of the page until you release it.

## Without the engine

A window without `MARGEN_ENGINE_STYLE` gives `MARGEN_NOT_SUPPORTED_ERR` when you ask for a style.
