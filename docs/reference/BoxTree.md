---
interface: BoxTree
engine: Layout
---

# BoxTree

The laid-out boxes of a window or an element, as `boxes` returns them: for each box, its position and size in CSS
pixels, the element or text it was made for, and its children. It is a snapshot taken when `boxes` was called, held
as one block of native data, so passing it around costs nothing and reading it does not touch the document.

Use it to draw the page with your own renderer, to test layout, or to measure many elements at once instead of
calling `getBoundingClientRect` on each.

Note: not implemented yet. How a program will read each box is not decided. To measure an element today, use
`getBoundingClientRect` in a window with the `Layout` engine.

```example
tree = boxlayout.boxes(window)
count = tree.length
```

## length

The number of boxes in the tree.

Returns: a whole number; 0 for an element that generates no box (for example one with `display: none`).

```example
count = tree.length
```
