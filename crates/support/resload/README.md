# resload

WebKit's resource loading values: requests and responses with their header maps and HTTP cache rules, form data encoding, blob data, Subresource Integrity metadata, `data:` URLs, `Content-Range` values, and the memory cache with the cached resources it holds. Every answer comes from the engine's own C++, so it is the answer WebKit gives when it loads a page.

## What it is

Everything WebKit loads (a style sheet, an image, a font, a `fetch()`) starts as a `ResourceRequest`, comes back as a `ResourceResponse` and a body, and is kept in the `MemoryCache` as a `CachedResource` that the pages using it are clients of. This crate holds those objects and the rules around them, and nothing that starts a load: the frame loader, the document's resource loader and the network layer are in crates above it, and the cached resources that decode into style sheets, fonts and SVG documents are with the crates that own those objects. The cached image is here, without the drawable image its bytes become: an image layer above installs a `CachedImageContentProvider` that makes it, and without one an image loads and keeps its bytes and has no image and no size yet.

| Area | Engine code |
|---|---|
| Requests and responses | `ResourceRequest`, `ResourceResponse` and their bases, `ResourceError`, `NetworkLoadMetrics`, `ResourceLoaderOptions` and the fetch options, `HTTPHeaderValues`, `SameSiteInfo`, the frame and fetch identifiers |
| HTTP caching | `CacheValidation` (freshness, age, `Vary`), `ParsedContentRange` |
| Policies | `CrossOriginAccessControl` and `CrossOriginPreflightResultCache` (CORS), `CrossOriginEmbedderPolicy`, `CrossOriginOpenerPolicy`, `PolicyContainer`, `IPAddressSpace`, `ContentSecurityPolicyResponseHeaders` |
| Bodies | `FormData` and `FormDataBuilder` (form submission encodings), `SharedBuffer`, `BlobData`, `BlobRegistry` (the registry interface; the implementation is installed), `ThreadableBlobRegistry`, `URLKeepingBlobAlive`, `DataURLDecoder` |
| Integrity | `ResourceCryptographicDigest` (parsing and hashing, with the SHA-2 of `margen-wtf`), `SubresourceIntegrity` (parsing the metadata and matching a resource against it) |
| The cache | `CachedResource`, its handle, client and request, `CachedRawResource` (`fetch()` and `XMLHttpRequest` loads), `CachedScript`, `CachedImage` (images, with the `CachedImageContent` interface of the drawable image and `ImageObserver`), `MemoryCache`, `KeepaliveRequestTracker`, `ResourceRequester`, and the interfaces loads go through (`ResourceLoadDriver`, `ResourceLoadHandle`, `SVGImageCacheHandle`, `CachedImageClient`) |

## What it takes and gives

| Takes | Gives |
|---|---|
| A URL, a method, headers, a body | A request with its header map; whether it is conditional; the request a redirect leads to |
| A URL, a MIME type, a status, headers | A response; its `Cache-Control` directives, `max-age` and freshness lifetime; its suggested file name; its `Content-Range`; which request headers it varies on |
| A form data set, an encoding and an `enctype` | The encoded body and, for `multipart/form-data`, the boundary and the length with file contents |
| An `integrity` attribute | Its hash expressions |
| A `data:` URL | Its MIME type, charset and body |
| A request, a response and a body | A cached resource, its clients' notifications, and the memory cache's insert, lookup, prune and evict |

Results are plain Rust values; requests, responses, form data and cached resources are handles to the engine objects.

## Rust API

Everything is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `Request` | `new(url)`; `url`, `method`, `referrer`, `origin`, `content_type`, `user_agent`, `first_party_for_cookies`, `cache_partition` and their setters; `header`, `set_header`, `add_header`, `remove_header`, `headers`; `cache_policy` (`CachePolicy`); `is_conditional`, `make_unconditional`; `set_body`, `body`; `redirected(response, ...)`; `==` |
| `Response` | `new(url, mime_type, expected_length, encoding)`; `set_status`, `status`, `status_text`, `url`, `mime_type`, `text_encoding_name`, `expected_content_length`, `suggested_filename`, `content_range`; header access as for requests; `is_successful`, `is_redirection`, `is_attachment`, `has_cache_directive(CacheDirective)`, `max_age`, `freshness_lifetime(received_at)`; `varying_request_headers(request)`, `vary_matches(original, request)` |
| `FormData` | `encode(entries, encoding, FormEncoding)` with `FormEntry::text` and `FormEntry::file`; `from_bytes`; `bytes`, `boundary`, `len` |
| `parse_integrity`, `digest`, `decode_data_url`, `ContentRange::parse`, `sanitize_suggested_filename` | The value parsers |
| `CachedResource`, `Client`, `memory_cache` | A raw resource for a request and a document origin, `finish(response, body)`, its state and body, `matches_integrity(metadata)`; clients that keep it live; `memory_cache::{add, remove, lookup, size, set_capacities, prune_dead, prune_dead_to, evict_all}` |
| `CachedResource::new_image`, `ImageClient` | An image resource: `image_size_at_zoom`, `natural_image_size`, `has_image_content`, `has_drawable_image`, `will_paint_broken_image`; image clients that keep it live and count what it tells them |

```rust
use resload::{memory_cache, CachedResource, FormData, FormEncoding, FormEntry, Request, Response};

let mut request = Request::new("https://example.com/search");
request.set_method("POST");
let body = FormData::encode(&[FormEntry::text("q", "a b&c")], "UTF-8", FormEncoding::UrlEncoded);
request.set_body(Some(&body));
assert_eq!(request.body().unwrap(), b"q=a+b%26c");

let resource = CachedResource::new(&Request::new("https://example.com/data.json"), "https://example.com");
let mut response = Response::new("https://example.com/data.json", "application/json", Some(2), None);
response.set_status(200, "OK");
resource.finish(&response, b"{}");
assert!(memory_cache::add(&resource));
assert_eq!(memory_cache::lookup(&Request::new("https://example.com/data.json#x")), Some(resource.id()));
```

**Threading.** The engine's strings are not shared between threads and the memory cache belongs to the main thread, so every call runs on the process's one engine thread ([`margen_wtf::engine`](../../internal/margen-wtf/README.md#the-engine-thread)), which every Margen crate shares. You can call the functions from any thread; calls are serialized.

## What C++ it compiles

The `.cpp` files listed in [native/sources.txt](native/sources.txt), plus the bridge between Rust and C++, [shim/resload_ffi.cpp](shim/resload_ffi.cpp).

These files live here and nowhere else, and are edited here. They were moved from `webkit/` and from the crates that held the headers before this one existed (`domtree`, `cssparse`). The crates above reach the headers through this crate's include root. [native/forwarding.tsv](native/forwarding.tsv) lists the `<WebCore/X.h>` names that other code uses for the headers, and [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKit. The plan is [docs/plans/resload.md](../../../docs/plans/resload.md).

## Dependencies

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../../internal/margen-wtf/README.md), [`webdata`](../../internal/webdata/README.md) (URLs, origins, MIME types, HTTP header maps), [`gfxtypes`](../../internal/gfxtypes/README.md) (a few geometry and image value types in headers) |
| Build | [`margen-build`](../../internal/margen-build/README.md), `cc` |
| System libraries | Those of `margen-wtf` (GLib, ICU) |

Crates that use it: [`textshape`](../textshape/README.md) (`SharedBuffer` for font data), [`imgcodec`](../imgcodec/README.md) (`SharedBuffer` for image bytes), [`cssparse`](../../cssparse/README.md) (loader options and cache policies of style sheets and CSS URL values) and [`domtree`](../../domtree/README.md), and through them `htmlparse`, `markdom` and `svgdom`.

## Build and test

```bash
cargo test -p resload
```

Setup is described once, in [CONTRIBUTING.md](../../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../../scripts/margen-build).

Tests: [tests/values.rs](tests/values.rs) (requests and their header maps, conditional requests and equality, redirects, responses, cache control and freshness, `Vary`, form encodings, multipart bodies with files, integrity metadata, `data:` URLs, `Content-Range`), [tests/memory_cache.rs](tests/memory_cache.rs) (the insert, lookup, prune and evict cycle of the memory cache, with live and dead resources and least-recently-used pruning), [tests/image.rs](tests/image.rs) (an image loaded with no image layer: its state, bytes, empty size and clients) and [tests/boundary.rs](tests/boundary.rs) (every include resolves to this crate or the crates below it; every file is recorded). `cargo test` also runs the documentation example in `src/lib.rs`.

## Status

Builds and passes its tests on its own, on top of `webdata`, `gfxtypes` and `margen-wtf`.

Not here, on purpose (details in [docs/DECISIONS.md](../../../docs/DECISIONS.md) and [docs/STUBS.md](../../../docs/STUBS.md)):

- **The cached resources that decode into upper objects:** `CachedCSSStyleSheet` and the style sheet imports (in `cssparse`), `CachedFont` (fonts), `CachedSVGDocument` and `CachedSVGFont` (the SVG DOM), and the image, font and SVG parts of `CachedResourceSlot`.
- **Drawable images:** `Image`, `BitmapImage`, `SVGImage` and their decoders are paint-layer code. `CachedImage` reaches them through the `CachedImageContentProvider` the engine installs (`installDrawableImageContent`), and asks for sizes with `CachedImage::RendererInputs` (an image orientation and a client) instead of a renderer.
- **The loaders:** `CachedResourceLoader`, `SubresourceLoader`, the frame and document loaders, and the cookie jar, which builds `Cookie` headers from the page. Cached resources reach cookies through `CookieRequestHeaderProvider`.
- **The DOM's file objects:** `Blob`, `File`, `FileList` and `DOMFormData` are DOM objects. Form submission turns a `DOMFormData` into the plain `FormDataEntry` list this crate encodes.
- **`internalError()`**, whose description is a localized string.
- **File I/O:** a multipart body's length and the blob registry's file references read file sizes through WTF's `FileSystem`, as WebKit does.
