---
interface: Layout
engine: none
---

# Layout

The layout engine, from the `margen-boxlayout` package. With it (and `Style`, which it builds on) in a window's
engines, the window lays out the document in its viewport: block and inline layout, floats, tables, positioning, text
shaping and line breaking, flexbox, grid, columns and form controls. After a change, only what changed is laid out again.

Geometry members need it: `getBoundingClientRect` and `getClientRects` of an element or a range, `checkVisibility`,
`elementFromPoint`, and the `offset`, `client` and `scroll` sizes and positions, such as `offsetWidth`. With it,
`getComputedStyle` gives the sizes boxes really have. The output functions `boxes`, `record` and `rasterize` will need it
too.

Note: "designed" on this page is the mark of the whole Margen-only API. The engine itself already works in a `Window`
in Rust, C, C++, Python and Bun, for the geometry members above. In a document with content the engine cannot lay out
(`content-visibility: auto`, for example) the geometry members fail with `NotSupportedError`, which names the
content. Scrolling fails the same way. The full list is in docs/STUBS.md ("The Layout engine on the Window").

Note: the output functions are designed in docs/BINDINGS.md ("The public API"), not implemented yet.

## constructor

Makes the layout engine, to put in a window's `engines` together with `Style`. It takes no settings.

Returns: a `Layout` engine.

Errors: none here; a window whose engines include `Layout` but not `Style` fails to construct with
`NotSupportedError`.

```example
layout = new Layout()
```
