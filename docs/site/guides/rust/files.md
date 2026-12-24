---
title: Load files
group: Tasks
order: 8
summary: Bring your own style sheets.
short: Margen fetches nothing. Find each link, get its file, and put a `<style>` in its place.
search: open, read, download, image, css, stylesheet
---

{{program load}}

The file `theme.css` holds `h1 { color: seagreen }`.

## You are in control

Your `fetch` decides what a page may have. It can read a folder, ask a cache or use an HTTP client. It can also say no.

## Addresses

Set `base_url` in {{Window.constructor as WindowInit}}. The `href` property of a link then gives the full address.
