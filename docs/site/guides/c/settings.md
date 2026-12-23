---
title: Window settings
group: Tasks
order: 6
summary: Choose the size, the sharpness and the theme of a page.
short: Fill in a {{Window.constructor as margen_window_init}}. Set the defaults first, then change what you need.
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
| `engines`, `engine_count` | none |

## A wrong value

No window is made, and {{Window.constructor}} gives the reason as a status.
