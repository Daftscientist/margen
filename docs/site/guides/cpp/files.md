---
title: Load files
group: Tasks
order: 8
summary: Answer what a page asks for.
short: Margen never opens files or the network. It asks a function of yours for each file a page needs.
search: open, read, download, image, css, stylesheet, font, fetch, hook, Load, Response, Request, Controls, Rule
---

{{program load-page}}

The file `theme.css` holds `h1 { color: seagreen }`. [Loading](../loading.md) explains the idea.

## Your function

It gets a `Request` with `url()`, `kind()` and `headers()`, and returns a `Response`. If it throws, that file fails and the page goes on.

## Answer later

{{program load-later}}

Take a `Reply` as well, keep it, and use it from any thread. Destroying it ends the request.

## Rules and limits

Put {{Controls}} around your hook to allow hosts, set limits or share a {{Cache}}. A {{Recording}} loads the same page again without the network. Private and local addresses are then refused unless you allow them.
