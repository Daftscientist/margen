---
interface: SVGGeometryElement
engine: none
---

# SVGGeometryElement

A shape of a drawing. It knows how long its line is, also when nothing draws it.

## isPointInFill

Whether a point is inside the shape.

Errors: `NotSupportedError`: only the code that paints knows this.

Engine: Layout, later

## isPointInStroke

Whether a point is on the line, as wide as it is drawn.

Errors: `NotSupportedError`: only the code that paints knows this.

Engine: Layout, later
