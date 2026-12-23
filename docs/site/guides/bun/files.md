---
title: Load files
group: Tasks
order: 8
summary: Bring your own HTML from a file or the web.
short: Margen never opens files or the network. Bun does, and hands over the text.
search: open, read, download, image, css, stylesheet
---

{{program read-file}}

## Many files at once

{{program cook-files as languages.js}}

Read them together, then open them one after the other.

## From the web

`await (await fetch(url)).text()` gives you the HTML. Pass the address as `baseURL`, so that short links have something to start from.

## Styles

{{program load-styles}}

Margen does not fetch the files a `<link>` names, so put each in a `<style>`. [Loading files](../loading.md) tells you why.
