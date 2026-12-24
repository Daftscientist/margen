---
title: Quickstart
group: Start
order: 2
summary: Open a page, change it and print it.
short: A small program that opens a page, changes a heading and prints the result.
search: build, run, compile
---

First, [build Margen once](install.md).

Save this as `quickstart.c`.

{{program quickstart}}

## Build and run it

```sh
export PKG_CONFIG_PATH=$(echo ~/margen/sdk/margen-*/lib/pkgconfig)
cc quickstart.c $(pkg-config --cflags --libs margen) \
  -Wl,-rpath,$(pkg-config --variable=libdir margen) -o quickstart
./quickstart
```

## What happened

- {{Window.constructor}} read your HTML, as a browser does.
- {{Document.querySelector}} found the heading.
- {{Node.textContent=}} changed its text.
- The last lines gave back what the program owned.

The page lives in memory. Nothing opens on your screen.
