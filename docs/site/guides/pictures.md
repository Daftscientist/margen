---
title: Make a picture
order: 7
summary: Turn an HTML file into a PNG with one command.
short: The `html-to-png` program draws an HTML file. It works from any language, because it is one command.
search: png, screenshot, image, render
---

```sh
html-to-png --width 520 --height 330 --scale 2 invoice.html invoice.png
```

{{picture invoice}}

## Get the program

Build it once, in your copy of [Margen's source](https://github.com/Daftscientist/margen):

```sh
cargo build --release -p html-to-png
```

It is then in `target/release`.

## The options

- `--width` and `--height` set the size of the page.
- `--scale 2` makes it sharp on phones and good screens.
- `--fonts` names a folder of font files to use.
- `--transparent` leaves the paper out.

## What it draws

Text, colours, borders, floats and boxes you place yourself. It tells you when a page uses something it cannot draw. {{status}} has the list.

## From your own code

Run the command from any language, as the demo on the {{home}} does. In Rust you can also [call it as a function](rust/pictures.md).
