---
interface: Load
spec: https://github.com/Daftscientist/margen/blob/main/docs/DECISIONS.md#2026-12-21-no-browser-layer-the-engines-loader-asks-the-host-and-browsing-is-hooks-supersedes-the-browser-group-and-browser-layer-entries
engine: none
---

# Load

The loading engine. With it in a window's engines, the page's own resources load: style sheets from
`<link rel=stylesheet>` and `@import`, web fonts from `@font-face`, images, `<object>` data and SVG references.
Without it, nothing is loaded except `data:` URLs and inline style (`<style>` elements and `style` attributes), and
every other request fails with an error that says to add `Load`.

The engine does what a browser's loader does: it decides what the page needs, resolves each URL against the
document's base URL, builds the request, checks the response against CORS and the page's Content-Security-Policy,
and applies what arrives (a style sheet restyles the page, a font lays out the text that uses it again). It never
touches the network or the disk itself. Getting the bytes is your job: you give it a **hook**, a function from a
`LoadRequest` to a `LoadResponse`, and it calls the hook once for each resource.

That keeps you in control of what a page can reach. A hook can serve files from one directory, call an HTTP client,
answer from a recording, or refuse. Ready-made hooks for files and HTTP will come as separate, optional packages; none
is part of the engine.

Note: designed in docs/DECISIONS.md ("no browser layer; the engine's loader asks the host"), not implemented yet.

## constructor

Makes the loading engine with your hook, to put in a window's `engines`. The hook is called once per request, on the
thread whose call caused the request, with the URL, the kind of resource (`style`, `font`, `image`, ...) and the
request headers. It returns the response: a status, a content type, headers and the body; or a response with `error`
set to fail the request as a network error would.

The options turn the browser's checks off: `cors: false` accepts cross-origin fonts and other resources that a browser
would refuse without an `Access-Control-Allow-Origin` header, and `csp: false` ignores the page's
Content-Security-Policy. Both are on by default, so a page renders as a browser would render it.

Returns: a `Load` engine.

Note: the hook answers synchronously for now. Asynchronous hooks (an `async def` in Python, a function returning a
promise in Bun, a future in Rust) are planned with the completions of docs/BINDINGS.md section 14, which bring back
every promise-shaped member. Call `window.loaded()` to wait until every response has been applied before you read
styles, geometry or output.

Note: in C the hook writes its answer into `out`, which the engine has filled with the defaults. Strings and byte
slices you put there only need to stay valid until the hook returns: the engine copies them.

Note: an exception or panic inside the hook fails that request; it never reaches the engine.

```python
from pathlib import Path
from margen import Load, Window

root = Path("site").resolve()

def serve_files(request):
    # Serve only files under ./site, and refuse everything else.
    if not request["url"].startswith("https://example.com/"):
        return {"error": "only example.com is served"}
    path = (root / request["url"].removeprefix("https://example.com/")).resolve()
    if root not in path.parents or not path.is_file():
        return {"status": 404}
    return {"body": path.read_bytes(), "content_type": "text/css" if path.suffix == ".css" else ""}

window = Window(html=html, base_url="https://example.com/", engines=[Load(serve_files)])
window.loaded()
```

```ts
import { readFileSync } from "node:fs";
import { Load, Window } from "margen";

// Serve /app.css from disk and refuse everything else.
const load = new Load((request) =>
  request.url === "https://example.com/app.css"
    ? { contentType: "text/css", body: readFileSync("site/app.css") }
    : { error: `not served: ${request.url}` });
const window = new Window({ html: "<link rel=stylesheet href=/app.css>", baseURL: "https://example.com/", engines: [load] });
window.loaded();
```

```rust
let load = Load::new(|request: &LoadRequest| match std::fs::read(format!("site{}", request.url.trim_start_matches("https://example.com"))) {
    Ok(body) => LoadResponse { body, ..Default::default() },
    Err(e) => LoadResponse { error: Some(e.to_string()), ..Default::default() },
}, None)?;
```

```cpp
void with_loading()
{
    margen::Load load([](const margen::LoadRequest& request) {
        margen::LoadResponse response;
        response.error = "nothing is served yet: " + request.url;
        return response;
    });
}
```

```c
/* A hook that refuses every request: the page renders with inline style and data: URLs only. */
static void refuse_all(void* user_data, const margen_load_request* request, margen_load_response* out)
{
    (void)user_data;
    (void)request;
    out->error = margen_str_from_cstr("this host loads nothing");
}

static margen_status make_load(margen_load** out)
{
    margen_load_hook hook = { .invoke = refuse_all, .user_data = NULL, .free_user_data = NULL };
    return margen_load_new(hook, NULL, out);
}
```
