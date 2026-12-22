---
title: Quickstart
group: Start
order: 2
summary: Open a page, change it and print it.
short: A small program that opens a page, changes a heading and prints the result.
---

Save this as `quickstart.c`. [Install](install.md) has the commands that build and run it.

{{program quickstart}}

## What happened

- `margen_window_new` read your HTML, as a browser does.
- `margen_document_query_selector` found the heading.
- `margen_node_set_text_content` changed its text.
- The last lines gave back what the program owned.

The page lives in memory. Nothing opens on your screen.

## Next

- [Five small helpers](helpers.md) that make programs shorter
- [Who owns what](ownership.md)
- [Find elements](find.md)
