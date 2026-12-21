---
interface: DisplayList
engine: Layout
---

# DisplayList

A recording of everything needed to paint a window or an element: rectangles, borders, text runs, images, clips and
transforms, in painting order, as `record` returns it. It is a snapshot held as one block of native data. Pass it to
`rasterize` for pixels, or read it to draw with your own renderer (a GPU, a PDF writer, a test that checks what would
be painted).

Note: designed in docs/BINDINGS.md ("The public API"), not implemented yet. Reading the items one by one is not
designed in detail yet; `length` is the part that is.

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
