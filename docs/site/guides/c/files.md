---
title: Load files
group: Tasks
order: 8
summary: Answer what a page asks for.
short: Margen never opens files or the network. It asks a function of yours for each file a page needs.
search: open, read, download, image, css, stylesheet, font, fetch, hook, load, response, request, controls, limits
---

{{program load-page}}

The file `theme.css` holds `h1 { color: seagreen }`. [Loading](../loading.md) explains the idea.

## Your function

The request is yours only during the call, so copy what you keep. The reply stays valid until you answer it.

Answer once, now or later, from any thread: `margen_load_reply_send`, `margen_load_reply_fail` or `margen_load_reply_drop`.

## Limits

The settings of the window hold the limits, by number:

```c
init.load_limits[MARGEN_LOAD_LIMIT_REQUESTS] = 50;
init.load_limits[MARGEN_LOAD_LIMIT_PAGE_TIMEOUT] = 10000; /* milliseconds */
```

## Rules

Put {{Controls}} around your hook to allow hosts or share a {{Cache}}. A {{Recording}} loads the same page again without the network. Private and local addresses are then refused unless you allow them.
