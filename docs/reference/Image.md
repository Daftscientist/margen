---
interface: Image
engine: Layout
---

# Image

Pixels, as `rasterize` returns them: 8-bit RGBA, not premultiplied, in rows from the top left. Its size is the
recorded area in CSS pixels times the scale you rasterized at.

Note: designed in docs/BINDINGS.md ("The public API"), not implemented yet.

```example
image = pixpaint.rasterize(list)
png = image.toPNG()
```

## width

The image's width in pixels.

Returns: a whole number of pixels.

```example
width = image.width
```

## height

The image's height in pixels.

Returns: a whole number of pixels.

```example
height = image.height
```

## toPNG

Encodes the image as a PNG file.

Returns: the bytes of the file (a `bytes` object in Python, a `Uint8Array` in JavaScript, owned bytes in Rust, C++ and
C).

```example
png = image.toPNG()
```
