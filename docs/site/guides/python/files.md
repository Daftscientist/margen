---
title: Load files
group: Tasks
order: 8
summary: Answer what a page asks for, and bring your own HTML.
short: Margen never opens files or the network. It asks a function of yours for each file a page needs.
search: open, read, download, image, css, stylesheet, font, fetch, hook, Load, Response, Request, Controls, Limits, Rule
---

{{program load-page}}

The file `theme.css` holds `h1 { color: seagreen }`. [Loading](../loading.md) explains the idea.

## Your function

It gets a request with `url`, `kind` (`"style"`, `"font"` or `"image"`) and `headers`. It returns a `Response` with status, headers and body, from any HTTP client you like.

If it raises an error, that file fails and the page goes on. The error goes to `sys.unraisablehook`.

## With asyncio

{{program load-async}}

Many requests then run at once. A coroutine function also works with plain {{Window.loaded}} when no event loop is running.

## Rules and limits

{{program load-rules}}

`Controls` also takes a `Cache` that windows share, and a `Recording` to play back later. Private and local addresses are refused unless you allow them.

## Open a page from a file

{{program read-file}}
