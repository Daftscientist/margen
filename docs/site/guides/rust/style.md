---
title: Read styles
group: Tasks
order: 3
summary: Ask which value of a CSS property wins.
short: Open the window with the style engine. Then ask for the computed style of any element.
---

{{program style}}

## `?` and `Option`

Asking for a style can fail, so each call gives a `Result` and `?` passes the error on. `query_selector` also gives an `Option`: `None` when nothing matches.

## Computed values

You get final values. `50vw` in a window 800 wide is `400px`, and `teal` is `rgb(0, 128, 128)`.

Media queries see the window's settings, so the dark window gets the gold rule.

## It stays up to date

{{program live-style}}

Ask once and keep it. It borrows nothing from the window, so you can change the page while you hold it.

## Without the engine

A window without `Engine::Style` gives a `NotSupportedError` when you ask for a style.
