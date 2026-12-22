---
interface: pixpaint
engine: Layout
---

# pixpaint

The rasterizer's output function. `rasterize` turns a display list into pixels on the CPU, with the same results on
every machine.

Note: designed in docs/BINDINGS.md ("The public API"), not implemented yet.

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
import { rasterize } from "@margen/pixpaint";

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

```c
static margen_status save_png(margen_display_list* list, const char* path)
{
    margen_image* image = NULL;
    margen_u8_array png = { NULL, 0 };
    margen_rasterize_options options;
    margen_rasterize_options_default(&options);
    options.scale = 2;

    margen_status status = margen_pixpaint_rasterize(list, &options, &image);
    if (status == MARGEN_OK)
        status = margen_image_to_png(image, &png);
    if (status == MARGEN_OK) {
        FILE* file = fopen(path, "wb");
        if (file) {
            fwrite(png.items, 1, png.len, file);
            fclose(file);
        }
    }
    margen_u8_array_free(png);
    margen_image_release(image);
    return status;
}
```
