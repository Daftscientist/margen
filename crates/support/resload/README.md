# resload

WebKit's resource loading values: requests and responses, HTTP cache rules, form data, blobs, integrity metadata, `data:` URLs and the memory cache.

A support crate. The pipeline crates pull it in; you rarely name it yourself.

## What it is

Everything WebKit loads (a style sheet, an image, a font, a `fetch()`) starts as a request, comes back as a response and a body, and is kept in the memory cache as a cached resource. This crate holds those objects and the rules around them, and nothing that starts a load: you supply the bytes, through a fetch callback, when a crate asks for them. Every answer comes from the engine's own C++.

| Takes | Gives |
|---|---|
| A URL, a method, headers, a body | A request with its header map; whether it is conditional; the request a redirect leads to |
| A URL, a MIME type, a status, headers | A response; its `Cache-Control` directives, `max-age` and freshness; its `Content-Range`; which request headers it varies on |
| A form data set, an encoding and an `enctype` | The encoded body (and the multipart boundary and length) |
| An `integrity` attribute, a `data:` URL | Its hash expressions; its MIME type, charset and body |
| A request, a response and a body | A cached resource, and the memory cache's insert, lookup, prune and evict |

An image loads and keeps its bytes here, but has no image and no size until a crate that can decode it is linked.

## Rust API

In [src/lib.rs](src/lib.rs): `Request`, `Response`, `FormData`, the value parsers (`parse_integrity`, `digest`, `decode_data_url`, `ContentRange`), `CachedResource`, `Client` and the `memory_cache` functions. Every call runs on the process's one engine thread ([`margen_wtf::engine`](../../internal/margen-wtf/README.md#the-engine-thread)); you can call them from any thread.

```rust
use resload::{FormData, FormEncoding, FormEntry, Request, Response};
let mut request = Request::new("https://example.com/search");
request.set_method("POST");
let body = FormData::encode(&[FormEntry::text("q", "a b&c")], "UTF-8", FormEncoding::UrlEncoded);
request.set_body(Some(&body));
assert_eq!(request.body().unwrap(), b"q=a+b%26c");

let mut response = Response::new("https://example.com/search", "text/html", None, Some("utf-8"));
response.set_status(200, "OK");
response.set_header("Cache-Control", "max-age=60, must-revalidate");
assert_eq!(response.max_age(), Some(60.0));
```

## Crates it pulls in

[`margen-wtf`](../../internal/margen-wtf/README.md), [`webdata`](../../internal/webdata/README.md) (URLs, origins, MIME types, header maps) and [`gfxtypes`](../../internal/gfxtypes/README.md). No system library beyond theirs.

Not here, on purpose: the loaders (frame, document and network loading, cookies), the cached resources that decode into higher objects (style sheets, fonts, SVG documents), and the DOM's file objects. Details are in [docs/DECISIONS.md](../../../docs/DECISIONS.md) and [docs/STUBS.md](../../../docs/STUBS.md); the plan is [docs/plans/resload.md](../../../docs/plans/resload.md).

Its C++ is listed in [native/sources.txt](native/sources.txt); [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKit. Edit the files here.

## Build and test

```bash
cargo test -p resload
```

Setup is described once, in [CONTRIBUTING.md](../../../CONTRIBUTING.md#setup). [tests/values.rs](tests/values.rs) covers requests, responses, cache control, form encodings, integrity, `data:` URLs and `Content-Range`; [tests/memory_cache.rs](tests/memory_cache.rs) the insert, lookup, prune and evict cycle; [tests/image.rs](tests/image.rs) an image loaded with no image layer; [tests/boundary.rs](tests/boundary.rs) that every include resolves to this crate or the crates below it.
