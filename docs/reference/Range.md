---
interface: Range
engine: none
---

# Range

A part of a document between two points.

## expand

Grows the range to whole words, sentences or blocks. Where a word or a line ends depends on how the text is laid out.

Engine: Layout

Note: in a window without the layout engine there are no words and lines to find, and this fails
with a `TypeError`.

## getClientRects

The rectangles of what is in the range, one for each line.

Errors: `NotSupportedError` without the layout engine, and for a page it cannot lay out, such as one with `content-visibility: auto`.

Engine: Layout

## getBoundingClientRect

The smallest rectangle around what is in the range.

Errors: `NotSupportedError` without the layout engine, and for a page it cannot lay out, such as one with `content-visibility: auto`.

Engine: Layout
