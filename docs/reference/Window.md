---
interface: Window
engine: none
---

# Window

The one object you create. A `Window` holds a document made from your content, the settings a browser would give a
page (viewport size, pixel ratio, media type, colour scheme) and the engines you chose to run on it. From then on you
use the standard DOM and CSSOM through its `document`, exactly as a script in a browser would.

A window with no engines is a DOM-only window: parsing, querying and editing the tree all work, and nothing is styled
or laid out. Add `Style` for computed styles and `Layout` for geometry; the output functions (`boxes`, `record`,
`rasterize`) need both.

Note: designed in docs/BINDINGS.md ("The public API"), not implemented yet. The signatures on this page are the
design; the bindings do not provide them so far.

```python
from margen import Window
from margen.cssstyle import Style
from margen.boxlayout import Layout

window = Window(
    html="<!doctype html><h1 class=title>Hello</h1>",
    width=800,
    height=600,
    engines=[Style(), Layout()],
)
title = window.document.query_selector(".title")
print(window.get_computed_style(title).get_property_value("font-size"))
```

```ts
import { Window } from "margen";
import { Style } from "@margen/cssstyle";
import { Layout } from "@margen/boxlayout";

const window = new Window({
  html: "<!doctype html><h1 class=title>Hello</h1>",
  width: 800,
  height: 600,
  engines: [new Style(), new Layout()],
});
const title = window.document.querySelector(".title");
if (title) console.log(window.getComputedStyle(title).getPropertyValue("font-size"));
```

```rust
use margen::{Window, WindowInit};
use margen_boxlayout::Layout;
use margen_cssstyle::Style;

fn main() -> Result<(), margen::DomException> {
    let window = Window::new(&WindowInit {
        html: Some("<!doctype html><h1 class=title>Hello</h1>".into()),
        width: 800,
        height: 600,
        engines: vec![Style::new()?.into(), Layout::new()?.into()],
        ..Default::default()
    })?;
    if let Some(title) = window.document().query_selector(".title")? {
        println!("{}", window.get_computed_style(&title, None)?.get_property_value("font-size")?);
    }
    Ok(())
}
```

```cpp
#include <margen/window.hpp>
#include <margen/cssstyle.hpp>
#include <margen/boxlayout.hpp>
#include <iostream>

int main()
{
    margen::Style style;
    margen::Layout layout;
    margen::WindowInit init;
    init.html = "<!doctype html><h1 class=title>Hello</h1>";
    init.width = 800;
    init.height = 600;
    init.engines = { &style, &layout };
    margen::Window window(init);
    if (auto title = window.document().query_selector(".title"))
        std::cout << window.get_computed_style(*title).get_property_value("font-size") << "\n";
}
```

```c
#include <margen/window.h>
#include <margen/cssstyle.h>
#include <margen/boxlayout.h>

/* Makes a window with both engines; on success *out is a window you own and must release. */
static margen_status make_window(margen_window** out)
{
    margen_status status = MARGEN_OK;
    margen_style* style = NULL;
    margen_layout* layout = NULL;

    status = margen_style_new(&style);
    if (status != MARGEN_OK)
        goto done;
    status = margen_layout_new(&layout);
    if (status != MARGEN_OK)
        goto done;

    margen_engine* engines[] = { margen_style_as_engine(style), margen_layout_as_engine(layout) };
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = margen_str_from_cstr("<!doctype html><h1 class=title>Hello</h1>");
    init.width = 800;
    init.height = 600;
    init.engines = (margen_engine_slice){ engines, 2 };
    status = margen_window_new(&init, out);

done:
    /* The window keeps its own references to the engines; ours are released either way. */
    margen_layout_release(layout);
    margen_style_release(style);
    return status;
}
```

## constructor

Makes a window from a `WindowInit`: the content (`html`, or `url` with `baseURL`), the settings and the engines. Every
setting has a default, so the smallest window is just some HTML: 1280 by 720 CSS pixels, a pixel ratio of 1, `screen`
media and the `light` colour scheme, with no engines.

`html` is parsed as the document's source, as if it had been loaded from `baseURL` (or `about:blank`), with
`contentType` deciding how: `text/html` (the default) parses HTML, `application/xhtml+xml` and the XML types parse
XML. `url` asks the window to load the document itself, through the `Load` engine's hook, so it needs `Load` in the
engines. Engines are listed in any order; the window checks that every engine has the ones it builds on.

`fonts` lists where fonts come from, in the order they are tried (see `FontSource`). Left out, the window uses
Margen's bundled fonts, so the same page lays out the same on every computer; `fonts.system()` adds the machine's
installed fonts. `userStyleSheets` adds style sheets of your own below the page's, as a browser's user style sheet
would (a print theme, or defaults for unstyled pages).

Nothing outside the window is touched unless you ask: with no `Load` engine, only inline style and `data:` URLs are
used, and scripts never run (see `Document`).

Returns: the new window, with its document parsed and, if `Style` and `Layout` are in the list, ready to be styled
and laid out on first use.

Errors: `TypeError` if neither `html` nor `url` is given, or both are; `SyntaxError` if `url` or `baseURL` is not a
valid URL; `NotSupportedError` if an engine is missing one it needs, with a message that names what to add (for
example, `Layout` needs `Style`, and `url` needs `Load`); `NotFoundError` or `DataError` if a font source cannot be
read.

Note: `engines` is the only way to choose what runs. Listing an engine twice is allowed and has no extra effect.

```python
window = Window(html="<p>Hi</p>", base_url="https://example.com/")
```

```ts
const window = new Window({ html: "<p>Hi</p>", baseURL: "https://example.com/" });
```

```rust
let window = Window::new(&WindowInit {
    html: Some("<p>Hi</p>".into()),
    base_url: Some("https://example.com/".into()),
    ..Default::default()
})?;
```

```cpp
margen::WindowInit init;
init.html = "<p>Hi</p>";
init.base_url = "https://example.com/";
margen::Window window(init);
```

```c
static margen_status example(void)
{
    margen_window* window = NULL;
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = margen_str_from_cstr("<p>Hi</p>");
    init.base_url = margen_str_from_cstr("https://example.com/");
    margen_status status = margen_window_new(&init, &window);
    margen_window_release(window); /* releasing NULL does nothing */
    return status;
}
```

## document

The window's document: the tree parsed from your content. It is always the same document for the life of the window.

Returns: the document.

```example
document = window.document
title = document.title
```

## engines

The engines the window runs, in the order you listed them.

Returns: a list of `Engine` objects; empty for a DOM-only window.

```example
engines = window.engines
```

## innerWidth

The width of the viewport in CSS pixels: the `width` the window was made with. Media queries such as
`(min-width: 600px)` and the `vw` unit measure against it.

Returns: a whole number of CSS pixels.

```example
width = window.innerWidth
```

## innerHeight

The height of the viewport in CSS pixels: the `height` the window was made with. The `vh` unit and height media
queries measure against it.

Returns: a whole number of CSS pixels.

```example
height = window.innerHeight
```

## devicePixelRatio

How many device pixels make one CSS pixel. It decides which images `srcset` picks, what the `resolution` media
feature matches, and the default scale of `rasterize`.

Returns: the ratio, 1 by default.

```example
ratio = window.devicePixelRatio
```

## getComputedStyle

The style an element ends up with after every style sheet, inline style and inherited value has been applied: the
values a browser would use to render it. The returned declaration is read-only and live, so it reflects later changes
to the document.

`pseudoElement` asks for the style of a pseudo-element of the element instead, such as `"::before"`.

Returns: a read-only `CSSStyleDeclaration`. Read single properties with `getPropertyValue`; resolved values are in
absolute units where the specification says so (`font-size` in `px`, colours as `rgb()`).

Errors: `NotSupportedError` if the window has no `Style` engine.

Engine: Style

```example
heading = document.querySelector("h1")
style = window.getComputedStyle(heading)
size = style.getPropertyValue("font-size")
```

## requestAnimationFrame

Asks for a function to be called before the next frame. Frames happen when you move time forward with `advance`: the
callback runs once, receiving the window's time in milliseconds, and must request again to run on the next frame.

Returns: a handle (a whole number greater than 0) to pass to `cancelAnimationFrame`.

Errors: `TypeError` if the callback is not callable.

```python
def step(time):
    print("frame at", time)

handle = window.request_animation_frame(step)
window.advance(16)  # runs step
```

```ts
const handle = window.requestAnimationFrame((time) => console.log("frame at", time));
window.advance(16);
```

```rust
let handle = window.request_animation_frame(|time| println!("frame at {time}"))?;
window.advance(16.0)?;
```

```cpp
auto handle = window.request_animation_frame([](double time) { std::printf("frame at %f\n", time); });
window.advance(16);
```

```c
static void on_frame(void* user_data, double time)
{
    (void)user_data;
    printf("frame at %f\n", time);
}

static margen_status example(margen_window* window)
{
    uint32_t handle = 0;
    margen_frame_request_callback callback = { on_frame, NULL, NULL };
    margen_status status = margen_window_request_animation_frame(window, callback, &handle);
    if (status != MARGEN_OK)
        return status;
    return margen_window_advance(window, 16);
}
```

## cancelAnimationFrame

Cancels a callback requested with `requestAnimationFrame` before it runs. Cancelling a handle that has already run, or
was never given out, does nothing.

```example
window.cancelAnimationFrame(handle)
```

## advance

Moves the window's clock forward by `ms` milliseconds and runs everything that became due: animation frame callbacks,
CSS transitions and animations, and timers. Time in a window only moves when you call this, so rendering the same
content at the same time always gives the same result.

Errors: `RangeError` if `ms` is negative or not a finite number.

```example
window.advance(16)
```

## pointer

Delivers one pointer input to the window, as if a mouse moved, a button was pressed or released, or a wheel turned at
`x`, `y` (CSS pixels from the top left of the viewport). The window runs hit testing and dispatches the same events a
browser would (`pointermove`, `pointerdown`, `click`, `wheel` and so on) to the element under the point.

Errors: `NotSupportedError` if the window has no `Layout` engine, since finding the element under a point needs
geometry.

Engine: Layout

```python
window.pointer({"type": "down", "x": 120, "y": 40})
window.pointer({"type": "up", "x": 120, "y": 40})
```

```ts
window.pointer({ type: "down", x: 120, y: 40 });
window.pointer({ type: "up", x: 120, y: 40 });
```

```rust
use margen::{PointerInput, PointerInputType};

window.pointer(&PointerInput { type_: PointerInputType::Down, x: 120.0, y: 40.0, ..Default::default() })?;
window.pointer(&PointerInput { type_: PointerInputType::Up, x: 120.0, y: 40.0, ..Default::default() })?;
```

```cpp
window.pointer({ .type = margen::PointerInputType::Down, .x = 120, .y = 40 });
window.pointer({ .type = margen::PointerInputType::Up, .x = 120, .y = 40 });
```

```c
static margen_status click(margen_window* window, double x, double y)
{
    margen_pointer_input input;
    margen_pointer_input_default(&input);
    input.x = x;
    input.y = y;
    input.type = MARGEN_POINTER_INPUT_TYPE_DOWN;
    margen_status status = margen_window_pointer(window, &input);
    if (status != MARGEN_OK)
        return status;
    input.type = MARGEN_POINTER_INPUT_TYPE_UP;
    return margen_window_pointer(window, &input);
}
```

## key

Delivers one key input to the focused element (or the document body), dispatching `keydown` or `keyup` with the `key`
and `code` you give, as a browser does for a real keyboard. Typing into an editable element through `key` changes its
value.

```python
window.key({"type": "down", "key": "Enter", "code": "Enter"})
```

```ts
window.key({ type: "down", key: "Enter", code: "Enter" });
```

```rust
use margen::{KeyInput, KeyInputType};

window.key(&KeyInput { type_: KeyInputType::Down, key: "Enter".into(), code: "Enter".into(), ..Default::default() })?;
```

```cpp
window.key({ .type = margen::KeyInputType::Down, .key = "Enter", .code = "Enter" });
```

```c
static margen_status press_enter(margen_window* window)
{
    margen_key_input input;
    margen_key_input_default(&input);
    input.type = MARGEN_KEY_INPUT_TYPE_DOWN;
    input.key = margen_str_from_cstr("Enter");
    input.code = margen_str_from_cstr("Enter");
    return margen_window_key(window, &input);
}
```

## batch

Runs a function on the window's thread, in one hop, and waits for it. Any thread may use a window: the engine runs on a
thread of its own, and each call from your program's threads is handed to it and waited for. `batch` hands over the
whole function at once instead, so the calls inside it are direct, which is much faster for many small calls.

Errors: whatever the function raises is raised again by `batch`.

Note: the function runs on the window's thread, not on yours, so your thread's thread-local values are not visible
inside it. Do not make it wait for another thread that is using the library: the two would wait for each other.

Note: Python and Rust pass the window's document to the function, and Python, Rust and C++ return what it returns.

Note: C has no `margen_window_batch` yet. Use `margen_run_on_document_thread(job, context)`, which does the same.

Note: Bun has no `batch`: a JavaScript function cannot run on the engine's thread.

```python
def fill(document):
    for n in range(100):
        item = document.create_element("li")
        item.text_content = f"Item {n}"
        document.body.append_child(item)

window.batch(fill)
```

```ts
// Bun has no batch: make the calls one after another, or set innerHTML once.
for (let n = 0; n < 100; n++) {
  const item = window.document.createElement("li");
  item.textContent = `Item ${n}`;
  window.document.body?.appendChild(item);
}
```

```rust
window.batch(|document| {
    // Many calls, one hop to the window's thread.
})?;
```

```cpp
window.batch([&] {
    // Many calls, one hand-over: every call in here is direct.
});
```

```c
static void fill(void* context)
{
    margen_window* window = context;
    (void)window; /* many calls, all direct */
}

static bool example(margen_window* window)
{
    return margen_run_on_document_thread(fill, window);
}
```

## loaded

Waits until every resource the page has asked for so far has arrived (or failed) and been applied: style sheets,
`@import`, web fonts, images. Call it before reading computed styles, geometry or output if the page loads anything,
so you see the finished page. A request the page makes later, after a change you make, needs another call.

Note: without a `Load` engine there is nothing to wait for, and it returns at once.

Note: it blocks for now, in every language. An awaitable version (`await window.loaded()` in Python and Bun) comes
with the promise support of docs/BINDINGS.md section 14.

```example
window.loaded()
```
