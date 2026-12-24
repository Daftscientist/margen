---
interface: DOMRect
engine: none
---

# DOMRect

A rectangle you can change: a `DOMRectReadOnly` whose `x`, `y`, `width` and `height` can be set. It is what geometry
members such as `getBoundingClientRect` return, in CSS pixels relative to the viewport. The edges (`top`, `right`,
`bottom`, `left`) are inherited and follow the new values.

The rectangle is a copy: changing it does not move the element it was measured from.

```example
rect = new DOMRect(0, 0, 100, 50)
rect.width = 200
```

## constructor

Makes a rectangle from its position and size. Every argument is optional and defaults to 0.

Returns: a new rectangle.

```example
rect = new DOMRect(0, 0, 100, 50)
```

## x

The horizontal position of the origin, in CSS pixels. Setting it moves the rectangle without changing its size.

Returns: the position.

```example
rect.x = 30
right = rect.right
```

## y

The vertical position of the origin, in CSS pixels. Setting it moves the rectangle without changing its size.

Returns: the position.

```example
rect.y = 40
bottom = rect.bottom
```

## width

The width in CSS pixels. Setting it keeps `x` and moves the right edge.

Returns: the width.

```example
rect.width = 200
right = rect.right
```

## height

The height in CSS pixels. Setting it keeps `y` and moves the bottom edge.

Returns: the height.

```example
rect.height = 80
bottom = rect.bottom
```

## fromRect

Makes a rectangle from a `DOMRectInit` dictionary (`x`, `y`, `width`, `height`, each 0 when left out).

Returns: a new rectangle.

```python
rect = DOMRect.from_rect({"width": 100, "height": 50})
```

```ts
const rect = DOMRect.fromRect({ width: 100, height: 50 });
```

```rust
let rect = DomRect::from_rect(Some(&DomRectInit { width: 100.0, height: 50.0, ..Default::default() }))?;
```

```cpp
auto rect = margen::DOMRect::from_rect({ .width = 100, .height = 50 });
```

```c
static margen_status example(margen_dom_rect** out)
{
    margen_dom_rect_init init;
    margen_dom_rect_init_default(&init);
    init.width = 100;
    init.height = 50;
    return margen_dom_rect_from_rect(&init, out);
}
```
