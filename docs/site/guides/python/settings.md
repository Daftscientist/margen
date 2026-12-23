---
title: Window settings
group: Tasks
order: 6
summary: Choose the size, the sharpness and the theme of a page.
short: Pass settings by name when you open the window. What you leave out has a sensible value.
search: size, resize, viewport, dark mode
---

{{program settings}}

## The settings

| Setting | Without it |
|---|---|
| `html` | an empty page |
| `content_type` | `"text/html"` |
| `base_url` | `about:blank` |
| `width`, `height` | 1280 and 720 |
| `device_pixel_ratio` | 1 |
| `media_type` | `"screen"` |
| `color_scheme` | `"light"` |
| `engines` | none |

## A wrong value

{{program settings-error}}

The window is not opened. The error is a `TypeError`, so `except TypeError` catches it.
