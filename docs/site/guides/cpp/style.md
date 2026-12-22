---
title: Read styles
group: Tasks
order: 3
summary: Ask which value of a CSS property wins.
short: Open the window with the style engine. Then ask for the computed style of any element.
---

{{program style}}

## Computed values

You get final values. `50vw` in a window 800 wide is `400px`, and `teal` is `rgb(0, 128, 128)`.

Media queries see the window's settings, so the dark window gets the gold rule.

## It stays up to date

{{program live-style}}

Ask once and keep it. The style follows every change of the page.

## Without the engine

A window without `margen::Engine::Style` throws a `NotSupportedError` when you ask for a style.
