---
title: Window and engines
order: 2
summary: What a window is made from, the settings, and which engine each part of the API needs.
---

A `Window` is the one object you create. It holds a document made from your content, the settings a browser would
give a page, and the engines you chose to run on it. Everything else (the document, its elements, their styles and
boxes) you reach from the window, through the standard web APIs.

## What a window is made from

The window's init takes three kinds of thing:

| | Settings | Default |
|---|---|---|
| Content | `html` (or `url`), `contentType`, `baseURL` | `text/html`, `about:blank` |
| Settings | `width`, `height`, `devicePixelRatio`, `mediaType`, `colorScheme`, `fonts`, `userStyleSheets` | 1280 by 720, 1, `screen`, `light`, the bundled fonts, none |
| Engines | `engines` | none: a DOM-only window |

Every setting has a default, so the smallest window is some HTML. The names follow your language: `base_url` and
`device_pixel_ratio` in Python, Rust and C++, `baseURL` in Bun, fields of `margen_window_init` in C.

```python
from margen import Window

window = Window(
    html="<!doctype html><a href=leo>Profile</a>",
    base_url="https://example.com/users/",
    width=390, height=844, device_pixel_ratio=3,
    media_type="screen", color_scheme="dark",
)
print(window.document.query_selector("a").href)    # https://example.com/users/leo
```

```ts
import { Window } from "margen";

const window = new Window({
  html: "<!doctype html><a href=leo>Profile</a>",
  baseURL: "https://example.com/users/",
  width: 390, height: 844, devicePixelRatio: 3,
  mediaType: "screen", colorScheme: "dark",
});
console.log(window.document.querySelector("a")!.getAttribute("href"));
```

```rust
use margen::{ColorScheme, DomException, MediaType, Window, WindowInit};

fn phone_window() -> Result<Window, DomException> {
    Window::new(&WindowInit {
        html: Some("<!doctype html><a href=leo>Profile</a>".into()),
        base_url: Some("https://example.com/users/".into()),
        width: 390,
        height: 844,
        device_pixel_ratio: 3.0,
        media_type: MediaType::Screen,
        color_scheme: ColorScheme::Dark,
        ..Default::default()
    })
}
```

```cpp
#include <margen/margen.hpp>

margen::Window phone_window()
{
    margen::WindowInit init;
    init.html = "<!doctype html><a href=leo>Profile</a>";
    init.base_url = "https://example.com/users/";
    init.width = 390;
    init.height = 844;
    init.device_pixel_ratio = 3;
    init.media_type = margen::MediaType::Screen;
    init.color_scheme = margen::ColorScheme::Dark;
    return margen::Window(init);
}
```

```c
#include <margen/window.h>

/* On success *out is a window you own: release it with margen_window_release. */
static margen_status phone_window(margen_window** out)
{
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = margen_str_from_cstr("<!doctype html><a href=leo>Profile</a>");
    init.base_url = margen_str_from_cstr("https://example.com/users/");
    init.width = 390;
    init.height = 844;
    init.device_pixel_ratio = 3;
    init.media_type = MARGEN_MEDIA_TYPE_SCREEN;
    init.color_scheme = MARGEN_COLOR_SCHEME_DARK;
    return margen_window_new(&init, out);
}
```

The settings are the ones CSS reads: `width` and `height` are the viewport in CSS pixels, so `100vw` and media
queries such as `(max-width: 600px)` follow them; `devicePixelRatio` is what `resolution` media queries and `srcset`
see, and the default scale of `rasterize`; `mediaType` picks `@media screen` or `@media print` rules; `colorScheme`
is what `prefers-color-scheme` matches.

## Engines

An engine is a part of the browser you choose to run. Each one comes from its own package and is made on its own,
then listed in `engines`, in any order:

| Engine | Package | What it adds |
|---|---|---|
| `Style` | `margen-cssstyle` | The cascade: computed styles for every element, so `getComputedStyle`, `matchMedia` and animations work. |
| `Layout` | `margen-boxlayout` | Geometry: `getBoundingClientRect`, `offsetWidth`, `elementFromPoint`, scrolling, and the output functions. Needs `Style`. |
| `Load` | `margen` | Loading a page's own style sheets, fonts and images through a hook you supply. See [Loading, fonts and scripts](loading.md). |

The window checks the list when it is made. An engine whose base is missing is an error that says what to add, for
example `Layout needs Style: add margen.cssstyle.Style() to engines`. Listing an engine twice has no extra effect.

```example
style = new Style()
layout = new Layout()
```

The window keeps its own reference to each engine, so in C you release yours as soon as the window is made; the
{{Window}} page shows it.

## Which members need which engine

Every reference page says which engine each member needs, on its own line and in the member table. The rule of thumb:

- **No engine:** parsing, the tree, attributes, `classList`, `dataset`, `textContent`, `innerHTML`, selectors,
  events, ranges, mutation observers, and inline styles through `element.style`. A DOM-only window is the fastest
  way to read or rewrite HTML.
- **`Style`:** anything that depends on the cascade: `getComputedStyle`, `matchMedia`, `getAnimations`, and whether
  an element is focusable because it is rendered.
- **`Layout`:** anything that depends on geometry: `getBoundingClientRect`, `getClientRects`, `offset*`, `client*`,
  `scroll*`, `elementFromPoint`, `innerText`, and `boxes`, `record` and `rasterize`.

Calling a member whose engine is not in the list raises `NotSupportedError`, with a message that names the engine and
its package, so the fix is in the error.

## The document and the window

`window.document` is the document parsed from your content, the same one for the life of the window, and
`document.defaultView` is the window. The window has the web's window members (`innerWidth`, `devicePixelRatio`,
`getComputedStyle`, `requestAnimationFrame`) and a few of Margen's own:

- `advance(ms)` moves the window's clock: animations, transitions and `requestAnimationFrame` callbacks run as that
  much time passes. Nothing moves unless you call it, so output is repeatable.
- `pointer(...)` and `key(...)` deliver input, as a user would: hit testing, focus, `:hover`, and the full sequence of
  events.
- `batch(fn)` runs many calls in one hop to the window's thread (Bun has none; C calls it
  `margen_run_on_document_thread`); see [Threads](threads.md).
- `loaded()` waits for every resource the page asked for; see [Loading, fonts and scripts](loading.md).

```example
document = window.document
width = window.innerWidth
window.advance(16)
```

For a document on its own, with no window and no engines, `new Document()` gives an empty XML document and
`document.implementation.createHTMLDocument()` an empty HTML one. The web's `Document.parseHTMLUnsafe(html)`, which
parses a string into a document, is not in Margen's engine; make a DOM-only window instead.
