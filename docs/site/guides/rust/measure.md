---
title: Measure boxes
group: Tasks
order: 4
summary: Find where every box is and how big it is.
short: Open the window with the style and layout engines. Then ask any element for its rectangle.
search: getBoundingClientRect, offsetWidth, size, position, layout, flex, grid
---

{{program measure}}

## The rectangle

{{Element.getBoundingClientRect}} counts from the top left of the window, in CSS pixels. Padding and borders are part of the box.

{{HTMLElement.offsetWidth}} gives a whole number. {{Element.clientWidth}} leaves the border out, and {{Element.getClientRects}} has one rectangle for each line of a link.

{{Document.elementFromPoint}} goes the other way: it finds the topmost element at a point.

Change the page and ask again. Margen lays out only what changed.

## Pages it cannot lay out

{{program measure-error}}

Margen lays out what a browser does: text, floats, tables, flex, grid, columns and form controls.

The main exception is `content-visibility: auto`. It gives an `Err` that names the element.

## What is not there yet

- The page itself does not scroll. A box with `overflow` does, when your program says so.

## Without a window

{{program layout-crate}}

The `boxlayout` crate does the same one level below. There, `box_geometry` also has the margins and the padding, and `lines` gives each line of text.
