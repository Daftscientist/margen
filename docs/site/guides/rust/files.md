---
title: Load files
group: Tasks
order: 8
summary: Answer what a page asks for.
short: Margen never opens files or the network. It asks a function of yours for each file a page needs.
search: open, read, download, image, css, stylesheet, font, fetch, hook, Load, Response, Request, Controls, Limits, Rule
---

{{program load-page}}

The file `theme.css` holds `h1 { color: seagreen }`. [Loading](../loading.md) explains the idea.

## Your function

It gets a `Request` with `url`, `kind` and `headers`. It returns a `Response`, or a `LoadError` when there is none. A panic in it comes out of {{Window.loaded}}.

## Answer later

{{program load-later}}

Keep the `Reply` and use it from any thread. Dropping it ends the request. For an `async` function, use `hook::from_future`.

## Rules and limits

Put {{Controls}} around your hook to allow hosts, set limits or share a {{Cache}}. A {{Recording}} loads the same page again without the network. Private and local addresses are then refused unless you allow them.
