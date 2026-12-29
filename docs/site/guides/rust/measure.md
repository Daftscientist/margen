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

Change the page and ask again. Margen lays it out anew only when something changed.

## Pages it cannot lay out

{{program measure-error}}

A page with flex or grid gives an `Err` that names the element. So does one with form controls, or a picture without a size in a window that does not load pictures. Blocks, text, floats, positioned boxes and tables work, but [a few pages stop the program](https://github.com/Daftscientist/margen/blob/main/docs/KNOWN-ISSUES.md) (KI-72).

## What is not there yet

- Nothing scrolls. The scroll position is 0, and asking for another is an error.
- Transforms are not applied. You get the place before the `transform`.
- {{Document.elementFromPoint}} cannot say what is at a point of the page.

## Without a window

{{program layout-crate}}

The `boxlayout` crate does the same one level below. There, `box_geometry` also has the margins and the padding, and `lines` gives each line of text.
