---
title: Loading, fonts and scripts
order: 4
summary: What a page may load and how you decide, the fonts text is drawn with, and why scripts do not run.
---

A page in a browser reaches outside itself: style sheets, fonts, images, scripts. Margen reaches outside only when you
let it, and only in the way you choose. By default a window loads nothing, uses Margen's own fonts and runs no
scripts, so the same HTML gives the same result on every computer, and untrusted HTML cannot read your files or call
your network.

All of this is designed and documented here, and not implemented yet.

## What works with nothing set

Everything that is inside the HTML you pass:

- `<style>` elements and `style` attributes;
- `data:` URLs, in `<img src>`, `url(...)` in CSS and `@font-face`;
- SVG written inline in the page.

Anything else the page asks for (a `<link rel=stylesheet href=...>`, an `@import`, an `<img src=photo.jpg>`, a web
font) fails as a network error would in a browser, and the page renders without it.

## Letting a page load: the Load engine

To load a page's resources, add the `Load` engine with a **hook**: your function from a request to a response. The
engine does what a browser's loader does (it decides what the page needs, resolves each URL against the base URL,
checks CORS and the page's Content-Security-Policy, and applies what arrives); your hook only gets the bytes. That
keeps every decision about what a page may reach in your code.

```python
from pathlib import Path
from margen import Load, Window
from margen.cssstyle import Style
from margen.boxlayout import Layout

site = Path("site").resolve()

def from_disk(request):
    # Answer https://example.com/... from ./site, and nothing else.
    prefix = "https://example.com/"
    if not request["url"].startswith(prefix):
        return {"error": "not served"}
    path = (site / request["url"][len(prefix):]).resolve()
    if site not in path.parents or not path.is_file():
        return {"status": 404}
    return {"body": path.read_bytes()}

window = Window(
    html=open("site/index.html").read(),
    base_url="https://example.com/",
    engines=[Style(), Layout(), Load(from_disk)],
)
window.loaded()     # wait until the style sheets and fonts are applied
```

```ts
import { existsSync, readFileSync } from "node:fs";
import { Load, Window } from "margen";
import { Style } from "@margen/cssstyle";
import { Layout } from "@margen/boxlayout";

const prefix = "https://example.com/";
const fromDisk = new Load((request) => {
  if (!request.url.startsWith(prefix)) return { error: "not served" };
  const path = "site/" + request.url.slice(prefix.length);
  return existsSync(path) && !path.includes("..") ? { body: readFileSync(path) } : { status: 404 };
});
const window = new Window({
  html: readFileSync("site/index.html", "utf8"),
  baseURL: prefix,
  engines: [new Style(), new Layout(), fromDisk],
});
window.loaded();
```

```rust
use margen::{DomException, Load, LoadRequest, LoadResponse};

fn from_disk() -> Result<Load, DomException> {
    Load::new(
        |request: &LoadRequest| {
            let Some(rest) = request.url.strip_prefix("https://example.com/") else {
                return LoadResponse { error: Some("not served".into()), ..Default::default() };
            };
            match std::fs::read(std::path::Path::new("site").join(rest)) {
                Ok(body) if !rest.contains("..") => LoadResponse { body, ..Default::default() },
                _ => LoadResponse { status: 404, ..Default::default() },
            }
        },
        None,
    )
}
```

```cpp
#include <fstream>
#include <iterator>
#include <margen/margen.hpp>

margen::Load from_disk()
{
    return margen::Load([](const margen::LoadRequest& request) {
        margen::LoadResponse response;
        const std::string prefix = "https://example.com/";
        if (request.url.rfind(prefix, 0) != 0 || request.url.find("..") != std::string::npos) {
            response.error = "not served";
            return response;
        }
        std::ifstream file("site/" + request.url.substr(prefix.size()), std::ios::binary);
        if (!file) {
            response.status = 404;
            return response;
        }
        response.body.assign(std::istreambuf_iterator<char>(file), {});
        return response;
    });
}
```

```c
#include <margen/window.h>

/* Serves nothing but answers politely: every request fails with a message the window logs. */
static void refuse(void* user_data, const margen_load_request* request, margen_load_response* out)
{
    (void)user_data;
    (void)request;
    out->error = margen_str_from_cstr("this program loads nothing");
}

static margen_status make_loader(margen_load** out)
{
    margen_load_hook hook = { .invoke = refuse, .user_data = NULL, .free_user_data = NULL };
    return margen_load_new(hook, NULL, out);
}
```

A request has the URL (already resolved against the base URL), the kind of resource (`style`, `font`, `image`,
`object`, `svg`, or `document` for the window's own `url`) and the headers. A response has a status, a content type,
headers and the body; or `error`, which fails the request as a network error would.

Some things to know:

- **CORS and CSP are on**, as in a browser, so a page renders as Chrome or Safari would render it: a cross-origin web
  font without `Access-Control-Allow-Origin` is refused. `Load(hook, cors=False, csp=False)` turns the checks off.
  Margen keeps no cookies, so here CORS is about matching what a browser shows, not about protecting a user.
- **Your hook is the security boundary.** A page can ask for any URL, including `file:///etc/passwd` or an address on
  your private network. Only answer what you mean to: serve from one directory, allow a list of hosts, refuse the
  rest. Ready-made hooks for files and HTTP, with allow lists, limits and a recording mode, will come as separate,
  optional packages; none is part of the engine.
- **The hook runs on the thread whose call caused the request**, once per request, while that call waits, and answers
  synchronously for now (see [Threads](threads.md)). Asynchronous hooks come with the promise support described in the
  bindings design.
- **Wait for the page** with `window.loaded()` before you read styles, geometry or output: it returns once every
  request so far has been answered and applied. Without `Load` it returns at once.

```example
window.loaded()
state = document.readyState
```

## Fonts

Text is drawn with the fonts in the window's `fonts` setting, tried in order. When you leave it out, the window uses
Margen's **bundled fonts**: a small set with wide coverage of the world's scripts, shipped in the `margen` package.
They are the same everywhere, so a page lays out and paints the same on your laptop, a server and a CI runner. The
fonts installed on the machine are used only if you ask for them.

```python
from margen import Window, fonts

window = Window(
    html=html,
    fonts=[fonts.directory("brand/fonts"), fonts.file("extra/Emoji.ttf"), fonts.system()],
)
```

```ts
import { Window, fonts } from "margen";

const window = new Window({ html: "<p>Hi</p>", fonts: [fonts.directory("brand/fonts"), fonts.system()] });
```

```rust
use margen::{fonts, DomException, Window, WindowInit};

fn branded(html: &str) -> Result<Window, DomException> {
    Window::new(&WindowInit {
        html: Some(html.into()),
        fonts: Some(vec![fonts::directory("brand/fonts")?, fonts::system()?]),
        ..Default::default()
    })
}
```

```cpp
#include <margen/margen.hpp>

margen::Window branded(std::string_view html)
{
    auto brand = margen::fonts::directory("brand/fonts");
    auto installed = margen::fonts::system();
    margen::WindowInit init;
    init.html = std::string(html);
    init.fonts = std::vector<const margen::FontSource*>{ &brand, &installed };
    return margen::Window(init);
}
```

```c
#include <margen/window.h>

/* A window that tries the brand's fonts first, then the machine's. */
static margen_status branded(margen_str html, margen_window** out)
{
    margen_status status = MARGEN_OK;
    margen_font_source* brand = NULL;
    margen_font_source* installed = NULL;

    status = margen_fonts_directory(margen_str_from_cstr("brand/fonts"), &brand);
    if (status != MARGEN_OK)
        goto done;
    status = margen_fonts_system(&installed);
    if (status != MARGEN_OK)
        goto done;

    margen_font_source* sources[] = { brand, installed };
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = html;
    init.fonts = (margen_font_source_slice){ sources, 2 };
    status = margen_window_new(&init, out);

done:
    /* The window keeps what it needs; our references go either way. */
    margen_font_source_release(installed);
    margen_font_source_release(brand);
    return status;
}
```

Fonts a page declares with `@font-face` are resources like any other: they load through the `Load` engine, and with
no `Load` engine only `data:` URLs work. Font matching, fallback and text shaping are WebKit's.

## Your own style sheets

`userStyleSheets` adds style sheets below the page's own, as a browser's user style sheet would: defaults for
unstyled pages, a print theme, or a rule that hides cookie banners in screenshots. They need no loading.

```python
window = Window(html=html, user_style_sheets=["body { font: 16px/1.5 sans-serif }"])
```

The page's own sheets are in `document.styleSheets`, and `document.adoptedStyleSheets` with constructed
`CSSStyleSheet` objects works as on the web.

## Scripts do not run

Margen has no JavaScript engine. A page's `<script>` elements are parsed into the DOM, so you can read their text,
`type` and `src`, but they are never fetched or run. Event handler attributes such as `onclick` stay attributes and
are never compiled. `document.currentScript` is always null.

Your program is the script. What a page script would do, you do through the same DOM, CSSOM and events: find elements,
change classes, dispatch events, read layout. In Bun, where your program is JavaScript, you can go further and run a
page's own scripts yourself against the bound `window`: Margen gives you the script elements and the DOM, and your
code decides what runs.

```example
scripts = document.scripts
count = scripts.length
```
