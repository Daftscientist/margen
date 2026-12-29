---
interface: DisplayList
engine: Layout
---

# DisplayList

A recording of everything needed to paint a window or an element: rectangles, borders, text runs, images, clips and
transforms, in painting order, as `record` returns it. It is a snapshot held as one block of native data. Pass it to
`rasterize` for pixels, or read it to draw with your own renderer (a GPU, a PDF writer, a test that checks what would
be painted).

Note: not implemented yet. How a program will read each item is not decided.

```example
list = paintlist.record(window)
image = pixpaint.rasterize(list)
```

## length

The number of drawing commands in the list.

Returns: a whole number; 0 when nothing would be painted.

```example
count = list.length
```
