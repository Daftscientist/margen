---
interface: SVGGraphicsElement
engine: none
---

# SVGGraphicsElement

Anything in a drawing that can be drawn: shapes, text, pictures and groups.

## getBBox

The box around what it draws, in the units of the drawing.

Errors: `NotSupportedError` as long as the Layout engine does not lay out drawings.

Engine: Layout

## getCTM

The transform from its own units to those of its `<svg>`, or null.

Errors: `NotSupportedError` as long as the Layout engine does not lay out drawings.

Engine: Layout

## getScreenCTM

The transform from its own units to those of the window, or null.

Errors: `NotSupportedError` as long as the Layout engine does not lay out drawings.

Engine: Layout
