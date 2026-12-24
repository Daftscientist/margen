---
interface: Load
spec: https://github.com/Daftscientist/margen/blob/main/docs/LOADING.md
engine: none
---

# Load

The loading engine. With it in a window's engines, the page's own files load: style sheets from `<link rel=stylesheet>`
and `@import`, web fonts from `@font-face`, and pictures. Without it nothing is loaded except `data:` URLs and inline
style (`<style>` elements and `style` attributes).

The engine does what a browser's loader does: it decides what the page needs, resolves each URL against the
document's base URL, builds the request, checks the answer against CORS and the page's Content-Security-Policy,
and applies what arrives (a style sheet restyles the page, a font lays out the text that uses it again). It never
touches the network or the disk itself. Getting the bytes is your job: you give it a **hook**, a function from a request
to a response, and it is called once for each file.

That keeps you in control of what a page can reach. A hook can read files from one directory, call an HTTP client,
answer from a recording, or refuse. docs/LOADING.md describes requests, answers, limits and recordings in full.

## constructor

Makes the engine from your function, the hook. It gets a request, with the address and the kind of file, and gives back
the file with its status and type. It runs while the program waits for the page, on the thread that waits, and never while
the engine is busy. So a hook may use the window.

An error in a hook fails that one file, and the page goes on without it. A page may use 32 MiB for one answer, 256 MiB in
all and 2000 requests. One request may take 30 seconds and the page 120. You can change every limit.

The checks of a browser are on, for fonts and pictures of other sites (CORS) and for the page's own
Content-Security-Policy. You can turn each off.

Returns: the engine, for the window's `engines`.

```python
from pathlib import Path

from margen import Load, Window
from margen.cssstyle import Style
from margen.loader import Response


def answer(request):
    if request.url == "https://example.com/app.css":
        return Response(200, {"Content-Type": "text/css"}, Path("site/app.css").read_bytes())
    return Response(404)


html = "<link rel=stylesheet href=app.css><h1>Hello</h1>"
window = Window(html=html, base_url="https://example.com/", engines=[Style(), Load(answer)])
window.loaded()
```

```ts
import { Load, Window } from "margen";
import { Style } from "margen/cssstyle";

const load = new Load((request) => {
  if (request.url !== "https://example.com/app.css") return new Response(null, { status: 404 });
  return new Response("h1 { color: green }", { headers: { "content-type": "text/css" } });
});
const html = "<link rel=stylesheet href=app.css><h1>Hello</h1>";
const window = new Window({ html, baseURL: "https://example.com/", engines: [new Style(), load] });
await window.loaded();
```

```rust
let load = Load::new(hook::from_fn(|request: &Request| match request.url.as_str() {
    "https://example.com/app.css" => Ok(Response::ok("text/css", "h1 { color: green }")),
    _ => Ok(Response::with_status(404, "")),
}));
```

```cpp
margen::Load load([](const margen::load::Request& request) {
    if (request.url() != "https://example.com/app.css")
        return margen::load::Response(404);
    return margen::load::Response(200).header("Content-Type", "text/css").body("h1 { color: green }");
});
```

```c
#include <margen/loader.h>
#include <string.h>

static void answer(void* user_data, const margen_load_request* request, margen_load_reply* reply)
{
    (void)user_data;
    char url[256] = "";
    margen_load_request_url(request, url, sizeof url);
    if (strcmp(url, "https://example.com/app.css") != 0) {
        margen_load_reply_send(reply, margen_load_response_new(404));
        return;
    }
    static const char css[] = "h1 { color: green }";
    margen_load_response* response = margen_load_response_new(200);
    margen_load_response_set_header(response, margen_str_from_cstr("Content-Type"), margen_str_from_cstr("text/css"));
    margen_load_response_set_body(response, (const uint8_t*)css, sizeof css - 1);
    margen_load_reply_send(reply, response);
}

static margen_load_hook* make_hook(void)
{
    return margen_load_hook_new(answer, NULL, NULL);
}
```
