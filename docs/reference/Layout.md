---
interface: Layout
engine: none
---

# Layout

The layout engine, from the `margen-boxlayout` package. With it (and `Style`, which it builds on) in a window's
engines, the window lays out the document in its viewport: block, inline, flex and grid layout, text shaping and line
breaking. Geometry members such as `getBoundingClientRect`, `offsetWidth` and `elementFromPoint` need it, and so do
the output functions `boxes`, `record` and `rasterize`.

Note: designed in docs/BINDINGS.md ("The public API"), not implemented yet.

## constructor

Makes the layout engine, to put in a window's `engines` together with `Style`. It takes no settings.

Returns: a `Layout` engine.

Errors: none here; a window whose engines include `Layout` but not `Style` fails to construct with
`NotSupportedError`.

```example
layout = new Layout()
```
