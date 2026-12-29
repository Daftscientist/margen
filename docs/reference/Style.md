---
interface: Style
engine: none
---

# Style

The style engine, from the `margen-cssstyle` package. With it in a window's engines, the window matches selectors,
runs the cascade and computes every element's style, so `getComputedStyle` and everything that depends on computed
values works. Without it the document is a plain tree: inline `style` attributes can still be read and written
through `element.style`, because that needs no cascade.

## constructor

Makes the style engine, to put in a window's `engines`. It takes no settings.

Returns: a `Style` engine.

```python
from margen import Window
from margen.cssstyle import Style

window = Window(html="<h1>Hello</h1>", engines=[Style()])
```

```ts
import { Window } from "margen";
import { Style } from "margen/cssstyle";

const window = new Window({ html: "<h1>Hello</h1>", engines: [new Style()] });
```

```rust
use margen::{Engine, Window, WindowInit};

let window = Window::new(WindowInit {
    html: Some("<h1>Hello</h1>".into()),
    engines: vec![Engine::Style],
    ..Default::default()
})?;
```

```cpp
margen::Window window({ .html = "<h1>Hello</h1>", .engines = { margen::Engine::Style } });
```

```c
static margen_status example(margen_window** out)
{
    const margen_engine engines[] = { MARGEN_ENGINE_STYLE };
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = margen_str_from_cstr("<h1>Hello</h1>");
    init.engines = engines;
    init.engine_count = 1;
    return margen_window_new(&init, out);
}
```
