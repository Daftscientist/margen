---
title: Load files
group: Tasks
order: 8
summary: Bring your own HTML from a file or the web.
short: Margen never opens files or the network. Python does, and hands over the text.
search: open, read, download, image, css, stylesheet
---

{{program read-file}}

## From the web

Use any HTTP library. Pass the text as `html`, and the address as `base_url`. Short links in the page then have something to start from.

## Styles

{{program load-styles}}

Margen does not fetch the files a `<link>` names, so put each in a `<style>`. [Loading files](../loading.md) tells you why.
