---
interface: SVGSVGElement
engine: none
---

# SVGSVGElement

An `<svg>` in the page, or the root of a file with a drawing.

```example
drawing = document.querySelector("svg")
```


## getIntersectionList

The elements that touch a rectangle.

Errors: `NotSupportedError` as long as the Layout engine does not lay out drawings.

Engine: Layout

```example
found = drawing.getIntersectionList(rect, null)
count = found.length
```

## getEnclosureList

The elements that lie inside a rectangle.

Errors: `NotSupportedError` as long as the Layout engine does not lay out drawings.

Engine: Layout

```example
found = drawing.getEnclosureList(rect, null)
count = found.length
```

## checkIntersection

Whether an element touches a rectangle.

Errors: `NotSupportedError` as long as the Layout engine does not lay out drawings.

Engine: Layout

```example
yes = drawing.checkIntersection(element, rect)
```

## checkEnclosure

Whether an element lies inside a rectangle.

Errors: `NotSupportedError` as long as the Layout engine does not lay out drawings.

Engine: Layout

```example
yes = drawing.checkEnclosure(element, rect)
```
