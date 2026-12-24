---
title: Measure a page
group: Tasks
order: 4
summary: Find where every box is and how big it is.
short: The `boxlayout` crate lays a page out. Ask it for the box of any element.
search: getBoundingClientRect, offsetWidth, size, position, layout
---

{{program measure}}

## The parts it uses

This works one level below the window, with four crates:

- `domtree` holds the page.
- `markdom` reads the HTML into it.
- `cssstyle` works out the styles.
- `boxlayout` puts the boxes in place.

## What you get

`box_geometry` has the border box, and the margins, borders and padding around the content. `lines` gives each line of text.

## Pages it cannot lay out

You get an error that names what is missing, never a wrong answer. {{status}} has the list.
