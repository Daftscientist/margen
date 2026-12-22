---
title: Output
order: 5
summary: Get the box tree, a display list or pixels from a laid-out window or one element.
---

Once a window is laid out, three functions turn it into something you can use outside Margen. Each takes a window or
one element, and each comes from the package of the crate that does the work:

| Function | Package | Gives | Use it for |
|---|---|---|---|
| `boxes` | `margen-boxlayout` | a `BoxTree`: every box's position and size | measuring many elements at once, testing layout, your own renderer |
| `record` | `margen-paintlist` | a `DisplayList`: what painting would draw, in order | drawing with your own renderer (GPU, PDF), checking what would be painted |
| `rasterize` | `margen-pixpaint` | an `Image`: pixels, and PNG | screenshots, thumbnails, visual tests |

All three need a window with `Style` and `Layout` in its engines, and say so if they are missing. They are designed,
and not implemented yet.

## Pixels

`record` a window (or an element), then `rasterize` the display list. `scale` multiplies every coordinate, so 2 gives
an image twice as wide and tall, for high-density screens.

```python
from pathlib import Path
from margen import Window
from margen.cssstyle import Style
from margen.boxlayout import Layout
from margen.paintlist import record
from margen.pixpaint import rasterize

window = Window(html=Path("card.html").read_text(), width=640, height=400, engines=[Style(), Layout()])
image = rasterize(record(window), scale=2)
Path("card.png").write_bytes(image.to_png())         # 1280 by 800 pixels
```

```ts
import { Window } from "margen";
import { Style } from "@margen/cssstyle";
import { Layout } from "@margen/boxlayout";
import { record } from "@margen/paintlist";
import { rasterize } from "@margen/pixpaint";

const window = new Window({ html: await Bun.file("card.html").text(), width: 640, height: 400,
                            engines: [new Style(), new Layout()] });
const image = rasterize(record(window), { scale: 2 });
await Bun.write("card.png", image.toPNG());          // 1280 by 800 pixels
```

```rust
use margen::{DomException, Window, WindowInit};
use margen_boxlayout::Layout;
use margen_cssstyle::Style;
use margen_pixpaint::RasterizeOptions;

fn screenshot(html: &str) -> Result<Vec<u8>, DomException> {
    let window = Window::new(&WindowInit {
        html: Some(html.into()),
        width: 640,
        height: 400,
        engines: vec![Style::new()?.into(), Layout::new()?.into()],
        ..Default::default()
    })?;
    let list = margen_paintlist::record(&(&window).into())?;
    let image = margen_pixpaint::rasterize(&list, Some(&RasterizeOptions { scale: 2.0 }))?;
    image.to_png()
}
```

```cpp
#include <cstdint>
#include <vector>
#include <margen/margen.hpp>

std::vector<std::uint8_t> screenshot(const std::string& html)
{
    margen::Style style;
    margen::Layout layout;
    margen::WindowInit init;
    init.html = html;
    init.width = 640;
    init.height = 400;
    init.engines = { &style, &layout };
    margen::Window window(init);
    auto list = margen::paintlist::record(&window);
    return margen::pixpaint::rasterize(list, { .scale = 2 }).to_png();
}
```

```c
#include <stdio.h>
#include <margen/window.h>
#include <margen/paintlist.h>
#include <margen/pixpaint.h>

/* Paints a laid-out window into a PNG file at twice its size. */
static margen_status screenshot(margen_window* window, const char* path)
{
    margen_status status = MARGEN_OK;
    margen_display_list* list = NULL;
    margen_image* image = NULL;
    margen_u8_array png = { NULL, 0 };
    margen_rasterize_options options;
    margen_rasterize_options_default(&options);
    options.scale = 2;

    margen_window_or_element target = { .tag = MARGEN_WINDOW_OR_ELEMENT_WINDOW, .value.window = window };
    status = margen_paintlist_record(target, &list);
    if (status != MARGEN_OK)
        goto done;
    status = margen_pixpaint_rasterize(list, &options, &image);
    if (status != MARGEN_OK)
        goto done;
    status = margen_image_to_png(image, &png);
    if (status != MARGEN_OK)
        goto done;

    FILE* file = fopen(path, "wb");
    if (file) {
        fwrite(png.items, 1, png.len, file);
        fclose(file);
    }

done:
    margen_u8_array_free(png);
    margen_image_release(image);
    margen_display_list_release(list);
    return status;
}
```

Rasterizing is done on the CPU, and the same display list gives the same pixels on every machine. With the bundled
fonts (the default; see [Loading, fonts and scripts](loading.md)) and a fixed window size, the same HTML gives the
same image everywhere, which is what visual tests need.

## One element

Pass an element instead of the window to get only that element and its descendants. Its position is kept, so a
display list of one card uses the same coordinates as the whole page; the image covers the element's border box and
anything that overflows it.

```example
card = document.querySelector(".card")
list = paintlist.record(card)
image = pixpaint.rasterize(list)
width = image.width
```

## Boxes

`boxes` gives the laid-out box tree: for every box, its position and size in CSS pixels relative to the viewport, the
element or text it was made for, and its children. It is a snapshot held as one block of native data, so getting it
is one call however big the page is, and reading it does not touch the document again. That makes it the fast way to
measure many elements: one `boxes` call instead of a `getBoundingClientRect` per element.

```example
tree = boxlayout.boxes(window)
count = tree.length
```

Reading individual boxes is not designed in detail yet; `length` is the part that is.

## When things change

Output always reflects the document as it is when you call the function: change the DOM or a style, call `record`
again, and the new display list shows the change. The window lays out again only what the change affected. Time
does not pass on its own: to capture an animation at 500 ms, call `window.advance(500)` first.

```example
classes = element.classList
classes.add("expanded")
window.advance(500)
list = paintlist.record(window)
```

If the page loads style sheets or fonts, call `window.loaded()` before you record, so the output shows the finished
page.
