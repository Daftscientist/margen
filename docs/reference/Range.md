---
interface: Range
engine: none
---

# Range

A part of a document between two points.

## expand

Grows the range to whole words, sentences or blocks. Where a word or a line ends depends on how the text is laid out.

Engine: Layout, later

## getClientRects

The rectangles of what is in the range, one for each line.

Errors: `NotSupportedError`: the layout engine answers for elements only, so far.

Engine: Layout

## getBoundingClientRect

The smallest rectangle around what is in the range.

Errors: `NotSupportedError`: the layout engine answers for elements only, so far.

Engine: Layout
