---
interface: pixpaint
engine: Layout
---

# pixpaint

The rasterizer's output function. `rasterize` turns a display list into pixels on the CPU, with the same results on
every machine.

Note: not implemented yet.

## rasterize

Draws a display list into an image. `scale` multiplies every coordinate: 2 gives an image twice as wide and twice as
tall, for high-density screens. The default is 1.

Returns: an `Image`.

Errors: `RangeError` if `scale` is not a positive finite number, or the image would be larger than the rasterizer can
allocate.

```python
from margen.pixpaint import rasterize

image = rasterize(display_list, scale=2)
Path("page.png").write_bytes(image.to_png())
```

```ts
import { rasterize } from "margen/pixpaint";

const image = rasterize(displayList, { scale: 2 });
await Bun.write("page.png", image.toPNG());
```

```rust
let image = margen_pixpaint::rasterize(&display_list, Some(&RasterizeOptions { scale: 2.0 }))?;
std::fs::write("page.png", image.to_png()?).expect("write page.png");
```

```cpp
auto image = margen::pixpaint::rasterize(display_list, { .scale = 2 });
auto png = image.to_png();
```
