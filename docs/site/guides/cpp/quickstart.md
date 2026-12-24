---
title: Quickstart
group: Start
order: 2
summary: Open a page, change it and read its style.
short: A small program that opens a page, changes it and prints the colour that wins.
search: CMakeLists.txt, build, run
---

First, [build Margen once](install.md).

Save this as `quickstart.cpp`.

{{program quickstart}}

## Build and run it

Save this file next to it.

{{file cmake/CMakeLists.txt}}

```sh
cmake -B build -DCMAKE_PREFIX_PATH=$(echo ~/margen/sdk/margen-*/)
cmake --build build
./build/hello
```

## What happened

- {{Window as margen::Window}} read your HTML, as a browser does.
- {{Document.querySelector}} found the heading.
- {{Element.classList}} gave it a class, and the CSS rule for that class began to apply.
- `Engine::Style` turned on styles. [Leave it out](../windows.md) when you only read or change a page.
- {{Window.getComputedStyle}} told you the colour that won.

The page lives in memory. Nothing opens on your screen, and nothing needs freeing.
