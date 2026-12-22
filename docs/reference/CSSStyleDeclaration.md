---
interface: CSSStyleDeclaration
engine: none
---

# CSSStyleDeclaration

A block of CSS declarations: property names with their values and `!important` flags. You meet it in two places.

- `element.style` is the element's inline style, the `style` attribute. It needs no engine: reading and writing it
  only edits the attribute. It holds only what was set there, not the element's final style.
- `window.getComputedStyle(element)` is the element's resolved style after the cascade, read-only and live. It needs
  the `Style` engine.

Property names are the CSS names (`background-color`, `--my-variable`), passed to `getPropertyValue`, `setProperty`
and `removeProperty`.

```example
style = element.style
style.setProperty("color", "rebeccapurple")
color = style.getPropertyValue("color")
```

## cssText

All the declarations as one string, in CSS syntax (`color: red; margin: 0px;`). Setting it replaces every declaration
with those parsed from the string; anything that does not parse is dropped, as in a style sheet.

Returns: the declarations as text.

Errors: `NoModificationAllowedError` when setting it on a computed style, which is read-only.

```example
text = style.cssText
style.cssText = "color: red; margin: 0"
```

## cssRules

Not part of any standard: always null in WebKit, and kept only for compatibility. Do not use it.

Returns: always null.

Spec: https://drafts.csswg.org/cssom/#the-cssstyledeclaration-interface
MDN: none

```example
rules = style.cssRules
```

## length

The number of properties declared. Shorthands count as the longhands they set: `margin: 0` counts as four.

Returns: a whole number.

```example
count = style.length
```

## parentRule

The style rule the declarations belong to, when they come from a style sheet (`selector { ... }`). For inline and
computed styles there is none.

Returns: the rule, or null.

```example
rule = style.parentRule
```

## item

The name of the property at a position, counting from 0, in the order the properties were declared (longhands for
shorthands).

Returns: the property name, or the empty string when the index is past the end.

```example
name = style.item(0)
```

## getPropertyValue

The value of a property, serialized as CSS. Shorthands are put together from their longhands when they can be.

Returns: the value, or the empty string if the property is not declared.

```example
color = style.getPropertyValue("color")
```

## getPropertyPriority

Whether a property is declared `!important`.

Returns: `"important"` if it is, otherwise the empty string.

```example
priority = style.getPropertyPriority("color")
```

## setProperty

Declares a property: its name, its value as CSS text, and optionally `"important"` as the priority. An empty value
removes the property. A value that does not parse for the property is ignored, and the declaration stays as it was.

Errors: `NoModificationAllowedError` on a computed style, which is read-only.

Note: custom properties (`--name`) accept any value and keep it as written.

```example
style.setProperty("color", "rebeccapurple")
style.setProperty("margin-top", "8px", "important")
```

## removeProperty

Removes a property's declaration. A shorthand removes all its longhands.

Returns: the value the property had, or the empty string if it was not declared.

Errors: `NoModificationAllowedError` on a computed style, which is read-only.

```example
old = style.removeProperty("color")
```
