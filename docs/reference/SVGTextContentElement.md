---
interface: SVGTextContentElement
engine: none
---

# SVGTextContentElement

Text of a drawing. Its letters have a place only when the drawing is laid out.

## getNumberOfChars

How many letters are drawn.

Errors: `NotSupportedError` as long as the Layout engine does not lay out drawings.

Engine: Layout

## getComputedTextLength

How long the text is.

Errors: `NotSupportedError` as long as the Layout engine does not lay out drawings.

Engine: Layout

## getSubStringLength

How long a part of the text is.

Errors: `NotSupportedError` as long as the Layout engine does not lay out drawings.

Engine: Layout

```example
length = text.getSubStringLength(0, 2)
```

## getStartPositionOfChar

Where a letter starts.

Errors: `NotSupportedError` as long as the Layout engine does not lay out drawings.

Engine: Layout

```example
point = text.getStartPositionOfChar(0)
x = point.x
```

## getEndPositionOfChar

Where a letter ends.

Errors: `NotSupportedError` as long as the Layout engine does not lay out drawings.

Engine: Layout

```example
point = text.getEndPositionOfChar(0)
x = point.x
```

## getExtentOfChar

The box around a letter.

Errors: `NotSupportedError` as long as the Layout engine does not lay out drawings.

Engine: Layout

```example
box = text.getExtentOfChar(0)
width = box.width
```

## getRotationOfChar

How far a letter is turned, in degrees.

Errors: `NotSupportedError` as long as the Layout engine does not lay out drawings.

Engine: Layout

```example
angle = text.getRotationOfChar(0)
```

## getCharNumAtPosition

The position of the letter at a point, or -1.

Errors: `NotSupportedError` as long as the Layout engine does not lay out drawings.

Engine: Layout

## selectSubString

Selects a part of the text.

Errors: `NotSupportedError` as long as the Layout engine does not lay out drawings.

Engine: Layout

```example
text.selectSubString(0, 2)
```
