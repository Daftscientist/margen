---
title: Window settings
group: Tasks
order: 6
summary: Choose the size, the sharpness and the theme of a page.
short: Pass an object with the settings you want. What you leave out has a sensible value.
search: size, resize, viewport, dark mode
---

{{program settings}}

## The settings

| Setting | Without it |
|---|---|
| `html` | an empty page |
| `contentType` | `"text/html"` |
| `baseURL` | `about:blank` |
| `width`, `height` | 1280 and 720 |
| `devicePixelRatio` | 1 |
| `mediaType` | `"screen"` |
| `colorScheme` | `"light"` |
| `engines` | none |

## A wrong value

{{program settings-error}}

The window is not opened, and `new Window` throws a `TypeError`.
