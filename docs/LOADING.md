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
| `limit` | A byte, request or redirect limit was reached. |
| `not-found` | Nothing is there: a missing file, or a request a recording does not hold. |
| `cancelled` | The load was given up before an answer came. |

A response with status 400 or above is a failed load, as in a browser: a style sheet answered with 404 is not
applied.

### Answering now or later

The engine never applies an answer inside your hook. Answers are applied on the document's thread the next time the
engine looks for them, so a hook can be any of these:

- **Synchronous**: answer before returning.
- **Callback**: keep the reply object and answer it later, from any thread (when your HTTP client calls back, say).
- **Asynchronous**: a Rust `async` function, a Python coroutine or a JavaScript promise (see section 7 for which
  languages have this today).

In Rust:

```rust
use loader::{hook, Kind, Request, Response};

// Answers at once.
let site = hook::from_fn(|request: &Request| match request.url.as_str() {
    "https://example.com/style.css" => Ok(Response::ok("text/css", "h1 { color: green }")),
    _ => Ok(Response::with_status(404, "")),
});

// An async function; its futures are polled on the document thread, so no executor is needed.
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

C++ has the same in [`margen/loader.hpp`](../crates/loader/include/margen/loader.hpp), with lambdas.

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
| Request and redirect limits | A request over the count, or a redirect over the limit for one load, is refused with `limit`. |
| Deny rules | A request that matches any deny rule is refused. |
| Allow rules | Once there is an allow rule, a request must match one. |
| Private and local addresses | **On by default.** Requests to `localhost`, loopback, private networks (10/8, 172.16/12, 192.168/16, fc00::/7), link-local and the cloud metadata address (169.254.169.254, `metadata.google.internal`) are refused, including the odd spellings such as `0x7f.1`. Allow them only for a hook that serves local content, such as files. |
| Cache | A shared cache answers repeated requests without asking the hook; `Cache-Control: no-store` answers and errors are not kept. |
| Concurrency | At most this many requests reach the hook at once; the rest wait their turn. |
| Request time limit | A request the hook has not answered in time ends with `timeout`. |
| Byte limits | An answer over the limit per response, or over the total, fails with `limit`. |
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
Without `Load` a window loads nothing but `data:` URLs and inline style, and `window.loaded()` returns at once. With
it, the page's requests go to the hook while the page is parsed and used; `window.loaded()` waits (it can be awaited,
or it blocks in C) until every answer has been applied, so what you read or render afterwards is the finished page;
`document.readyState` and the `load` event follow the requests, as in a browser.

## 7. What works today

Works and is tested:

- The hook, in Rust (immediate, later from any thread, `async`) and in C and C++ (immediate and later).
- The engine side, as WebKit's code asks it: a style sheet and its `@import`, fonts with and without CORS headers, an
  image, `data:` URLs, Content-Security-Policy refusals before the hook is asked, redirects (up to 20, with the CORS
  checks), status codes of 400 and above as failed loads, and a page with no hook.
- Controls on the requests a page makes: private addresses, rules, every limit, the cache, the log, and a page
  recorded, saved, read back and replayed with the same answers and no second request to the source.
- `load-files`.

Not yet:

- **`Load` in a window's `engines`.** The engine side is not yet attached to a `Window`'s document, so a window made
  from markup does not load its `<link>` style sheets yet, and `window.loaded()`, `document.readyState` and the load
  event do not follow loads yet. This needs a small addition to the DOM (a document's requester chosen when the
  window makes the document) and the `Window` code.
- **Python and Bun.** The hook as a Python coroutine or a JavaScript promise comes with `Load` in the window.
- **SVG documents by URL** (`<use href="icons.svg#star">`) and `<object>` data that is not an image are refused with a
  message saying so.
- **Cookies and credentials.** Requests carry no cookies; a hook that needs them adds its own headers.

The full list of what is left out on purpose is in [STUBS.md](STUBS.md).
