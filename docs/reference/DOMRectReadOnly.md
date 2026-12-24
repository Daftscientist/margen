---
interface: DOMRectReadOnly
engine: none
---

# DOMRectReadOnly

A rectangle that cannot be changed: a position (`x`, `y`) and a size (`width`, `height`) in CSS pixels, plus the
edges worked out from them (`top`, `right`, `bottom`, `left`). `DOMRect`, which geometry members return, adds setters.

The width and height can be negative, which flips the rectangle: `left` is always the smaller of `x` and `x + width`,
and `top` the smaller of `y` and `y + height`.

```example
rect = new DOMRectReadOnly(10, 20, 100, 50)
right = rect.right
```

## constructor

Makes a rectangle from its position and size. Every argument is optional and defaults to 0.

Returns: a new rectangle.

```example
rect = new DOMRectReadOnly(10, 20, 100, 50)
```

## x

The horizontal position of the rectangle's origin, in CSS pixels.

Returns: the position.

```example
x = rect.x
```

## y

The vertical position of the rectangle's origin, in CSS pixels.

Returns: the position.

```example
y = rect.y
```

## width

The width in CSS pixels; negative if the rectangle extends left of its origin.

Returns: the width.

```example
width = rect.width
```

## height

The height in CSS pixels; negative if the rectangle extends above its origin.

Returns: the height.

```example
height = rect.height
```

## top

The top edge: the smaller of `y` and `y + height`.

Returns: the edge's position.

```example
top = rect.top
```

## right

The right edge: the larger of `x` and `x + width`.

Returns: the edge's position.

```example
right = rect.right
```

## bottom

The bottom edge: the larger of `y` and `y + height`.

Returns: the edge's position.

```example
bottom = rect.bottom
```

## left

The left edge: the smaller of `x` and `x + width`.

Returns: the edge's position.

```example
left = rect.left
```

## fromRect

Makes a rectangle from a `DOMRectInit` dictionary (`x`, `y`, `width`, `height`, each 0 when left out).

Returns: a new rectangle.

```python
rect = DOMRectReadOnly.from_rect({"x": 10, "y": 20, "width": 100, "height": 50})
```

```ts
const rect = DOMRectReadOnly.fromRect({ x: 10, y: 20, width: 100, height: 50 });
```

```rust
let rect = DomRectReadOnly::from_rect(Some(&DomRectInit { x: 10.0, y: 20.0, width: 100.0, height: 50.0 }))?;
```

```cpp
auto rect = margen::DOMRectReadOnly::from_rect({ .x = 10, .y = 20, .width = 100, .height = 50 });
```

```c
static margen_status example(margen_dom_rect_read_only** out)
{
    margen_dom_rect_init init;
    margen_dom_rect_init_default(&init);
    init.x = 10;
    init.y = 20;
    init.width = 100;
    init.height = 50;
    return margen_dom_rect_read_only_from_rect(&init, out);
}
```
