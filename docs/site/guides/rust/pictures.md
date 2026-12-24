---
title: Make a picture
group: Tasks
order: 5
summary: Draw a page to a PNG from Rust.
short: Call `render` from the `html-to-png` crate. You get pixels, ready to save as a PNG.
---

{{program picture}}

{{picture invoice}}

## Add the crate

```sh
cargo add html-to-png --path ~/margen/examples/html-to-png
```

## Draw it yourself

{{program renderer}}

`display_list` stops before the pixels. It gives the drawing commands in order, so a game or a GPU can draw them its own way.
