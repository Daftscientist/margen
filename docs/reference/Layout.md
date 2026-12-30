---
interface: Layout
engine: none
---

# Layout

The layout engine, from the `margen-boxlayout` package. With it (and `Style`, which it builds on) in a window's
engines, the window lays out the document in its viewport: block and inline layout, floats, tables, positioning, text
shaping and line breaking, flexbox, grid, columns and form controls. After a change, only what changed is laid out again.

Geometry members need it: `getBoundingClientRect` and `getClientRects` of an element or a range, `checkVisibility`,
`elementFromPoint`, and the `offset`, `client` and `scroll` sizes and positions, such as `offsetWidth`. With it,
`getComputedStyle` gives the sizes boxes really have. The output functions `boxes`, `record` and `rasterize` will need it
too.

Note: in a document with content that the engine cannot lay out (`content-visibility: auto`, for example) the geometry
members fail with `NotSupportedError`, which names the content. A box scrolls when your program says so,
with `scrollTop` or `scrollTo`; the page itself does not. The full list is in
docs/STUBS.md ("The Layout engine on the Window").

## constructor

Makes the layout engine, to put in a window's `engines` together with `Style`. It takes no settings.

Returns: a `Layout` engine.

Errors: none here; a window whose engines include `Layout` but not `Style` fails to construct with
`NotSupportedError`.

```python
from margen import Window
from margen.boxlayout import Layout
from margen.cssstyle import Style

window = Window(html="<h1>Hello</h1>", engines=[Style(), Layout()])
```

```ts
import { Window } from "margen";
import { Layout } from "margen/boxlayout";
import { Style } from "margen/cssstyle";

const window = new Window({ html: "<h1>Hello</h1>", engines: [new Style(), new Layout()] });
```

```rust
use margen::{Engine, Window, WindowInit};

let window = Window::new(WindowInit {
    html: Some("<h1>Hello</h1>".into()),
    engines: vec![Engine::Style, Engine::Layout],
    ..Default::default()
})?;
```

```cpp
margen::Window window({ .html = "<h1>Hello</h1>", .engines = { margen::Engine::Style, margen::Engine::Layout } });
```

```c
static margen_status example(margen_window** out)
{
    const margen_engine engines[] = { MARGEN_ENGINE_STYLE, MARGEN_ENGINE_LAYOUT };
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = margen_str_from_cstr("<h1>Hello</h1>");
    init.engines = engines;
    init.engine_count = 2;
    return margen_window_new(&init, out);
}
```
