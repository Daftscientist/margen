# loader

**How a page gets its style sheets, fonts and images: the engine asks the host, through one hook.**

Where it sits: **Document** › Style › Layout › Paint. It sits beside the DOM: WebKit's code decides what a page needs, and this crate gets it.

A page names other files: `<link rel=stylesheet href=site.css>`, `@import url(base.css)`, `@font-face { src: url(f.woff2) }`, `<img src=a.png>`. WebKit's own code decides when each is needed and builds the request. This crate is what happens next. It checks the request against the page's Content-Security-Policy, asks the host for the bytes through one function, checks the answer against CORS, follows redirects, and hands the bytes to WebKit's style sheet, font and image code, which applies them.

There is no network, no file access and no operating-system call in this crate. Getting bytes is the host's job: the host writes one **hook**, `load(request) -> response`, that answers from memory, from files, from its own HTTP client, or not at all. The answer can come at once or later from any thread.

## Example

A hook that serves one style sheet, wrapped in controls that allow one site and at most 100 requests. This is the documentation example in [src/lib.rs](src/lib.rs).

```rust
use loader::{hook, Controls, Kind, Limits, Request, Response, Rule};

let site = hook::from_fn(|request: &Request| match request.url.as_str() {
    "https://example.com/style.css" => Ok(Response::ok("text/css", "h1 { color: green }")),
    _ => Ok(Response::with_status(404, "")),
});
let controls = Controls::new(site)
    .allow(Rule::new().host("example.com"))
    .limits(Limits { requests: Some(100), ..Limits::default() });
let answer = hook::load_blocking(&controls, Request::get("https://example.com/style.css", Kind::Style)).unwrap();
assert_eq!(answer.body, b"h1 { color: green }");
assert!(hook::load_blocking(&controls, Request::get("https://other.example/x.css", Kind::Style)).is_err());
```

```bash
margen-build loader          # or: cargo test -p loader
```

## What is in it

| Part | What it does |
|---|---|
| `Request`, `Response`, `Kind` | A request has a URL, a method, a kind (style, font, image, object, SVG document, other), a CORS mode, headers and, for a cross-origin CORS request, its origin. |
| `Hook`, `hook::from_fn`, `hook::from_future` | The host's function. It answers through a `Reply`, which can be moved to another thread. A Rust future can be a hook too. |
| `Load` | What a window is given: the hook, whether CORS and the page's Content-Security-Policy are enforced, and the limits. |
| `Session` | One window's requests on their way to the hook. They wait here, and the thread that waits for the page takes them, so the engine never calls a hook. |
| `Loader` | The requests of one document. Answers are applied when the document thread calls `poll()`, never inside the hook, so the host's event loop decides when they land. `wait()` and the `loaded()` future wait for all of them. |
| `Controls` | A wrapper around any hook: allow and deny rules by scheme, host, URL pattern and kind; blocking of private and local addresses (on by default); limits on bytes per response and in total, requests, redirects, concurrent requests and time; a shared `Cache`; recording; a request log. |
| `Recording` | Every answer the controls saw, saved to bytes and loaded back. `replay()` is a hook that answers from the recording and never reaches the network, so a page loads the same way twice. |
| `shim/HostResourceRequester` (feature `engine`) | The engine side: the document's requester that WebKit's code asks. It decodes `data:` URLs, checks CSP, fetches fonts in CORS mode, refuses cross-origin CORS answers without a matching `Access-Control-Allow-Origin`, follows up to 20 redirects with the CORS redirect checks, and delivers answers as WebKit's `SubresourceLoader` does. |

The C interface is [include/margen/loader.h](include/margen/loader.h), defined in Rust in [src/ffi.rs](src/ffi.rs); [include/margen/loader.hpp](include/margen/loader.hpp) is a header-only C++ layer over it. Ready-made hooks are separate crates: [`load-files`](../adapters/load-files/README.md) serves the files under one directory. There is no HTTP client in Margen; a host brings its own.

## What works today and what is planned

Works and is tested:

- Rust: hooks (immediate, later, from another thread, futures), the document loader, controls (rules, private addresses, every limit, cache, log), record and replay to and from bytes (`tests/hooks.rs`, `tests/controls.rs`, `tests/record.rs`).
- C and C++: the whole C interface and the C++ layer (`tests/c/loader_test.c`, `tests/cpp/loader_test.cpp`).
- The engine side, called directly as WebKit's code calls it: a style sheet, an `@import` sheet, fonts with and without CORS headers, images, `data:` URLs, CSP refusals before the hook is asked, redirects (including too many), and a document with no hook (`tests/engine.rs`).
- Controls between a page's requester and its hook: private and local addresses refused before the source is asked, rules by host and kind, limits on bytes, requests and the redirects the engine follows, and a page recorded, saved to bytes, read back and replayed with the same answers and no second request to the source (`tests/engine.rs`).

- In a `Window` (the `Load` engine of the [`margen`](../margen/README.md) crate): one page with sheets, `@import`, fonts and images, loaded, recorded and played back in Rust, C, C++, Python and Bun ([bindings/conformance/loading](../../bindings/conformance/loading)), and hooks that misbehave ([crates/margen/tests/loading.rs](../margen/tests/loading.rs)).

Not done yet (listed in [docs/STUBS.md](../../docs/STUBS.md), "The loader"; the guide for users is [docs/LOADING.md](../../docs/LOADING.md)):

- SVG documents referenced by URL (`<use href=other.svg#id>`) and `<object>` data: refused with a message.
- Cookies and credentials: requests carry no cookies; a hook that needs them adds its own headers.

## Inside: the C++ it compiles

Two files, [shim/HostResourceRequester.h](shim/HostResourceRequester.h) and [shim/HostResourceRequester.cpp](shim/HostResourceRequester.cpp), compiled against `domtree`, `cssparse`, `cssstyle` and WTF. They follow WebKit's `CachedResourceLoader` (LGPL) and `SubresourceLoader` (BSD) and carry those licences; the rest of the crate is `MIT OR Apache-2.0`.
