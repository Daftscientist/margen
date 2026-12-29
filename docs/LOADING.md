# Loading: how a page gets its style sheets, fonts and images

A web page names other files. `<link rel=stylesheet href=site.css>`, `@import url(base.css)`, `@font-face { src:
url(f.woff2) }` and `<img src=logo.png>` each ask for one. In a browser the browser fetches them. Margen is not a
browser and has no network: **Margen's engine decides what a page needs, and your program supplies the bytes.**

This page explains how that works, what the engine checks for you, and what you can control. The code is in the
[`loader`](../crates/loader/README.md) crate. Section 7 says what works today and what does not yet.

## 1. The idea in one paragraph

You give Margen one function, the **load hook**: it gets a request (a URL, what it is for, some headers) and answers
with a response (a status, headers, bytes) or an error. It can answer at once or later, from any thread. Everything
else is the engine's job, done with WebKit's own code: finding what the page needs, resolving each URL against the
page's address, checking the page's Content-Security-Policy, checking cross-origin answers (CORS), following
redirects, and handing the bytes to the style sheet, font and image code that applies them. Your hook can answer from
memory, from files, from an HTTP client of your choice, or refuse everything.

Without a hook nothing is fetched. Inline `<style>`, `style` attributes and `data:` URLs still work, because they
need no fetching.

## 2. The hook

A request has:

| Field | What it is |
|---|---|
| `url` | The absolute URL, already resolved against the page's address. |
| `method` | `GET` for everything the engine loads today. |
| `kind` | What it is for: `style` (`<link>`, `@import`), `font` (`@font-face`), `image` (`<img>`, `background-image`), `object` (`<object>`, `<embed>`), `svg` (an SVG document by URL), `other`. |
| `mode` | `no-cors`, `cors` or `same-origin`, as in the Fetch standard. Fonts are always `cors`. |
| `headers` | The headers the engine sets: `Accept`, and `Origin` for a cross-origin CORS request. |
| `origin` | The page's origin (`https://example.com`), or none for a page with an opaque origin. |
| `redirects` | How many redirects led to this request; 0 for the first. |

The answer is either a **response** (status, status text, headers, body, and optionally the URL it really came
from) or an **error** with a kind and a message:

| Error kind | Meaning |
|---|---|
| `network` | The source could not be reached or failed. |
| `refused` | A rule refused it, or there is no hook. |
| `timeout` | A time limit passed. |
| `limit-exceeded` | A byte, request or redirect limit was reached. |
| `not-found` | Nothing is there: a missing file, or a request a recording does not hold. |
| `cancelled` | The load was given up before an answer came. |

A response with status 400 or above is a failed load, as in a browser: a style sheet answered with 404 is not
applied.

### Answering now or later

A hook can be any of these:

- **Synchronous**: answer before returning.
- **Callback**: keep the reply object and answer it later, from any thread (when your HTTP client calls back, say).
- **Asynchronous**: a Rust `async` function, a Python coroutine function or a JavaScript function that returns a promise.

The first answer counts and a second one does nothing. An answer that comes after the window is gone does nothing either.
A reply that is dropped without an answer ends the request with `cancelled`. An error in the hook (an exception, a
rejected promise) fails that one request. In Rust a panic comes out of `window.loaded()`.

### Which thread calls the hook

**The thread that waits for the page calls the hook**: the one that called `window.loaded()` or, for programs with an event
loop, `window.poll_loaded()`. Requests wait in a queue until then, so making a window calls no hook.

The engine runs on a thread of its own, and it is never busy while a hook runs. So a hook may call the window it answers
for, start threads, take locks and block. While it blocks, the other requests of the page wait; answer later instead when
that matters. A hook must not call `window.loaded()` itself, because it would wait for its own answer: that fails with
`InvalidStateError`.

A function given to `window.batch(...)` runs on the engine's thread, so it cannot wait for the page: `window.loaded()` fails
there with `InvalidStateError`. Call it after the batch. Python's coroutines run on the event loop that awaits `window.loaded_async()`, or on a private
one when plain `window.loaded()` was called.

In Rust:

```rust
use loader::{hook, Kind, Request, Response};

// Answers at once.
let site = hook::from_fn(|request: &Request| match request.url.as_str() {
    "https://example.com/style.css" => Ok(Response::ok("text/css", "h1 { color: green }")),
    _ => Ok(Response::with_status(404, "")),
});

// An async function; its futures are polled on the thread that waits for the page, so no executor is needed.
let slow = hook::from_future(|request: Request| async move { Ok(Response::ok("text/plain", request.url.into_bytes())) });
```

In C, a hook is a function and a pointer of yours; answer with `margen_load_reply_send`, `margen_load_reply_fail` or
`margen_load_reply_drop`, now or from another thread ([`margen/loader.h`](../crates/loader/include/margen/loader.h)):

```c
static void serve(void* site, const margen_load_request* request, margen_load_reply* reply)
{
    margen_load_response* response = margen_load_response_new(200);
    margen_load_response_set_header(response, margen_str_from_cstr("Content-Type"), margen_str_from_cstr("text/css"));
    margen_load_response_set_body(response, (const uint8_t*)"h1 { color: green }", 19);
    margen_load_reply_send(reply, response);
}

margen_load_hook* hook = margen_load_hook_new(serve, NULL, NULL);
```

C++ has the same in [`margen/loader.hpp`](../crates/loader/include/margen/loader.hpp), with lambdas: one that returns the
response, or one that also takes a `Reply` and answers later.

```cpp
margen::Load load([](const margen::load::Request& request) {
    return margen::load::Response(200).header("Content-Type", "text/css").body("h1 { color: green }");
});
```

In Python a hook is a function or a coroutine function:

```python
from margen.loader import Load, LoadError, Response

async def fetch(request):
    answer = await client.get(request.url, headers=request.headers)
    if answer.status_code >= 500:
        raise LoadError("the server is down", "network")
    return Response(answer.status_code, answer.headers, answer.content)

load = Load(fetch)
```

In Bun a hook returns the web's own `Response`, or a promise of one:

```js
import { Load } from "margen/loader";

const load = new Load((request) => fetch(request.url, { headers: request.headers }));
```

## 3. What the engine does for you

These are the engine's checks, from WebKit's loader (`CachedResourceLoader` and `SubresourceLoader`). They run before
your hook is asked and after it answers, so a hook only fetches.

- **URLs** are resolved against the page's address (its base URL, or `<base href>`).
- **`data:` URLs** are decoded by the engine. Your hook never sees them.
- **Content-Security-Policy.** The page's policy is checked for every request and every redirect, with the directive
  of the request's kind (`style-src`, `font-src`, `img-src`, `object-src`). A refused request never reaches your hook.
  Turn this off with `csp=False`.
- **CORS.** A cross-origin request in `cors` mode (every font, and elements with a `crossorigin` attribute) carries an
  `Origin` header, and the answer must allow that origin with `Access-Control-Allow-Origin`; otherwise the load fails,
  as in a browser. Style sheets and images without `crossorigin` load cross-origin without the check. Turn the check
  off with `cors=False` (a cross-origin font then loads, which no browser would do).
- **Redirects.** Answer with 301, 302, 303, 307 or 308 and a `Location` header, and the engine asks your hook again
  for the new URL, at most 20 times in a row, checking CORS and the policy at each step. A hook that follows redirects
  itself can instead answer with the final response and set its URL.
- **Applying the answer.** Style sheets, `@import` sheets, fonts and images are given to WebKit's own code, which
  parses, decodes and applies them.

## 4. Controls: rules, limits, cache, record and replay

A page decides what it asks for, and a page can be hostile. The **controls** wrap any hook, yours or a ready-made one,
and decide what reaches it. In the order they apply:

| Control | What it does |
|---|---|
| Page time limit | After it, waiting requests end with `timeout` and new ones are refused. |
| Request and redirect limits | A request over the count, or a redirect over the limit for one load, is refused with `limit-exceeded`. |
| Deny rules | A request that matches any deny rule is refused. |
| Allow rules | Once there is an allow rule, a request must match one. |
| Private and local addresses | **On by default.** Requests to `localhost`, loopback, private networks (10/8, 172.16/12, 192.168/16, fc00::/7), link-local and the cloud metadata address (169.254.169.254, `metadata.google.internal`) are refused, including the odd spellings such as `0x7f.1`. Allow them only for a hook that serves local content, such as files. |
| Cache | A shared cache answers repeated requests without asking the hook; `Cache-Control: no-store` answers and errors are not kept. |
| Concurrency | At most this many requests reach the hook at once; the rest wait their turn. |
| Request time limit | A request the hook has not answered in time ends with `timeout`. |
| Byte limits | An answer over the limit per response, or over the total, fails with `limit-exceeded`. |
| Headers | Headers to add to every request that does not set them (`User-Agent`). |
| Recording | Every answer the hook gave is kept. |
| Log | Every request, in order, with how it ended and why. |

A rule matches by any of: scheme (`https`), host (`example.com`, `*.example.com` for subdomains), a pattern of the
whole URL (`*` is any run of characters) and kind.

Controls cannot see where a host name points: Margen has no network, so it judges only what the URL says. An HTTP
client that resolves names itself should also refuse private addresses it is about to connect to
(`loader::address::is_private_ip` does the check).

```rust
use std::time::Duration;
use loader::{Controls, Kind, Limits, Recording, Rule};

let recording = Recording::new();
let controls = Controls::new(site)
    .allow(Rule::new().host("example.com"))
    .allow(Rule::new().host("fonts.example").kind(Kind::Font))
    .limits(Limits { response_bytes: Some(5 << 20), requests: Some(200), page_timeout: Some(Duration::from_secs(10)), ..Limits::default() })
    .user_agent("my-renderer/1.0")
    .record(&recording);
```

### Record and replay

A recording keeps every answer. Saved to bytes and read back later, its `replay()` is a hook that answers from the
recording alone and refuses everything else with `not-found`, so a page loads exactly the same way again, with no
network: useful for tests, for reproducible output and for rendering offline.

```rust
let bytes = recording.to_bytes();
// ... later, or in another program:
let replay = Recording::from_bytes(&bytes)?.replay();
```

## 5. Ready-made hooks

Ready-made hooks are separate crates, so the engine itself never touches files or the network:

- [`load-files`](../crates/adapters/load-files/README.md) serves the files under one directory, for `file:` URLs or
  a URL prefix you choose (`https://example.com/`), and refuses anything outside the directory, symbolic links
  included.

There is no HTTP client in Margen. To load from the web, write a hook around the client you already use, and put it
behind controls.

## 6. In a window

A window gets loading the way it gets style: as an engine in its `engines` list, `Load(hook, cors=True, csp=True)`.
Without `Load` a window loads nothing but `data:` URLs and inline style, and `window.loaded()` returns at once.

```python
from margen import Layout, Load, Style, Window

window = Window(html=page, base_url="https://example.com/", engines=[Style(), Layout(), Load(hook)])
window.loaded()                   # or: await window.loaded_async()
window.document.ready_state       # "complete"
```

| Language | Wait for the page | One step, for an event loop |
|---|---|---|
| Rust, C++ | `window.loaded()` | `window.poll_loaded()` |
| C | `margen_window_loaded` | `margen_window_poll_loaded` |
| Python | `window.loaded()` | `await window.loaded_async()` |
| Bun | `await window.loaded()` | the same |

What happens, in order:

1. Making the window parses the page. Its requests are queued. `document.readyState` is `interactive`, and
   `DOMContentLoaded` has already fired. A window made without `html` is `complete` from the start.
2. `window.loaded()` gives the requests to your hook and applies the answers. A style sheet brings its `@import` sheets. A
   layout asks for the fonts it measures text with, and pictures of styles are asked for once the style is known. Each round
   may ask for more.
3. When nothing is left, `readyState` becomes `complete` and the `load` event fires on the window.

Styles and layout follow what arrives: the size of an `<img>` without `width` and `height`, the metrics of a web font, the
rules of a sheet. An image keeps its ratio, or the `aspect-ratio` of its style, when a style gives one size, a `max-width: 100%` or another limit. `load` and `error` events fire on `<link>`, `<style>` and `<img>` elements as in a browser. After you
change the page, call `window.loaded()` again to get what it needs now; the window's `load` event does not fire twice.

A page is not styled before its style sheets have arrived. With the `Animations` engine the first frame waits for them too,
so animations start with the styles that were loaded, at the window's time 0 if you have not moved the clock.

A page asks once for a style sheet, picture or font that it uses in several places at the same time.

### Limits of a window

Everything a hook answers is input the engine does not trust, and so is the page that asks. These limits hold without any
setting:

| Limit | Default |
|---|---|
| Bytes in one response | 32 MiB |
| Bytes in all responses | 256 MiB |
| Requests | 2,000 |
| Redirects in a row | 20 |
| Time for one request | 30 seconds |
| Time for the page | 120 seconds |

Change them with the `limits` of `Load`. A hook that never answers therefore ends `window.loaded()` after the time for one
request, and a page that asks for more each time something fails ends it with a `TimeoutError`.

`Load` does not refuse private addresses by itself: your hook may well serve `http://localhost/`. Put `Controls` around the
hook when a page you do not trust chooses the addresses.

## 7. What works today

Works and is tested, in Rust, C, C++, Python and Bun, with one page that all five load
([`bindings/conformance/loading`](../bindings/conformance/loading)):

- `Load` in a window's `engines`: `<link rel=stylesheet>`, `@import`, `@font-face`, `<img>`, `<picture>` and `srcset`, and
  pictures of styles, with the elements' events, `document.readyState` and the `load` event.
- Recording a page, and playing it back with the same layout and no request to the source.
- Hooks that answer at once, later or from another thread, that use the window, that never answer, answer twice, throw, or
  outlive the window.
- Content-Security-Policy, CORS, redirects, status codes of 400 and above as failed loads, every limit, rules, the shared
  cache and the log.
- `load-files`, from Rust.

Not yet:

- **SVG documents by URL** (`<use href="icons.svg#star">`), and `<object>`, `<embed>` and `<iframe>`: nothing is loaded for
  them.
- **What a browser shows for a broken image.** An `<img>` that failed and has no size is empty (0 by 0). With an `alt` text,
  which a browser would show, the `Layout` engine says that it cannot lay the page out.
- **Some sizes of images.** An `<img>` with only one size, or none, is a `NotSupportedError` in geometry when its style has size
  containment, vertical text, a keyword such as `stretch`, or a percentage height in a block whose own height is neither
  `auto` nor a plain length, and when the image is an SVG file with a `viewBox` but no `width` or `height`. Give the image
  both sizes to lay such a page out.
- **Lazy images.** An image with `loading="lazy"` is asked for at once, like any other.
- **Cookies and credentials.** Requests carry no cookies; a hook that needs them adds its own headers.
- **Node.** `Load` is for Bun; under Node it throws a `NotSupportedError`.

Navigation, storage and scripts are not part of loading. The full list of what is left out is in [STUBS.md](STUBS.md).
