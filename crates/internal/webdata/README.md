# webdata

WebKit's web value types: URLs and their origins, the rules for URL schemes, registrable domains, MIME types and `Content-Type` values, HTTP header names and tokens, referrer policies, the decoding of text resources, and the numbers and dates of form controls. Every answer comes from the engine's own C++, so it is the answer WebKit gives when it loads a page.

## What it is

Before WebKit loads anything it asks questions about values: is this URL same-origin with the page, may the page request it, is this scheme secure, is `image/webp` an image type, what is the charset in `text/html; charset=utf-8`, which `Referer` header does this request send, how are these bytes decoded. This crate holds the code that answers them, and nothing that loads, so every crate above it shares one copy.

| Area | Engine code |
|---|---|
| Origins | `SecurityOrigin`, `SecurityOriginData`: the origin of a URL, its serialization, same-origin and same-site comparisons, whether a document may request or display a URL, potentially trustworthy origins |
| Security policy | `SecurityPolicy` (referrer headers, local loads, the origin access allowlist), `OriginAccessPatterns`, `OriginAccessEntry`, `UserContentURLPattern`, `SecurityOriginPolicy` |
| URL rules | `LegacySchemeRegistry` (secure, local, no-access, display-isolated and CORS-enabled schemes), `BlobURL`, `PublicSuffixStore`, `RegistrableDomain`, `Site` |
| MIME and content types | `MIMETypeRegistry`, `ContentType`, `ParsedContentType` |
| HTTP values | `HTTPHeaderNames` (generated), `HTTPHeaderMap`, `HTTPParsers`, `HTTPHeaderField`, `RFC7230`, `ReferrerPolicy` |
| Text decoding | `TextResourceDecoder` and PAL's `TextEncodingDetector`, over the codecs in `margen-wtf` |
| Numbers and dates | `Decimal` (the exact decimal arithmetic of `<input type=number>` and `step`), `DateComponents` (the values of date, time, month, week and datetime-local inputs), `DateTimeFormat` (the reader of LDML date patterns such as `yyyy-MM-dd`). No Rust API yet: `domtree` uses them, and how a locale writes them is `domtree`'s (`domtree::localization`) |
| WebCore base | `ProcessIdentifier`, `ProcessQualified`, WebCore's log channels (`Logging`) |

URL parsing itself is WTF's and lives in [`margen-wtf`](../margen-wtf/README.md); this crate's API exposes it because the rest of the API takes URLs.

## What it takes and gives

| Takes | Gives |
|---|---|
| A URL, or a relative reference and a base URL | The parsed URL and its parts, or `None` |
| One or two URLs | The origin and its serialization; same-origin, same-site, may-request and may-display answers; whether the origin is potentially trustworthy; the registrable domain |
| A scheme | Whether it is secure, local, no-access, display-isolated or CORS-enabled |
| A MIME type | Whether it is an image, script, JSON, style sheet, font, XML or text type |
| A `Content-Type` value | Its essence, charset, parameters and normalized form, or `None` when it is invalid |
| A `Referrer-Policy` value; a policy, a URL and the page's URL | The policy; the `Referer` header the request sends |
| Bytes, a resource kind (plain text, CSS, XML) and a default encoding | The decoded text and the encoding used |

Results are plain Rust values. No engine objects escape the crate.

## Rust API

Everything is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `Url::parse(input)`, `Url::parse_with_base(input, base)` | Parse a URL. Fields `scheme`, `username`, `password`, `host`, `port` (`None` for the default port), `path`, `query` and `fragment` (`None` when absent, `Some("")` when empty); `as_str()` is the serialized URL. |
| `origin(url) -> Origin` | `serialization` (`https://example.com`, or `null`) and `opaque`. |
| `is_same_origin(a, b)`, `is_same_site(a, b)` | Compare the origins of two URLs. Opaque origins are never same-origin. |
| `can_request(document_url, url)`, `can_display(document_url, url)` | Whether a document may request a URL without CORS, or display it. |
| `is_potentially_trustworthy(url)`, `registrable_domain(url)` | Secure-context origins; the host's registrable domain. |
| `scheme_has_rule(scheme, SchemeRule)` | `Secure`, `Local`, `NoAccess`, `DisplayIsolated`, `CorsEnabled`. |
| `is_mime_type(mime_type, MimeKind)` | `Image`, `JavaScript`, `Json`, `StyleSheet`, `Font`, `Xml`, `Text`, `ImageVideoOrSvg`. |
| `ContentType::parse(value)` | `essence()`, `charset()`, `parameter(name)`, and `Display` for the normalized form. |
| `is_http_token(s)` | The RFC 7230 token syntax of header names and MIME type parts. |
| `ReferrerPolicy::parse_header(value)`, `ReferrerPolicy::referrer_for(url, referrer)` | Referrer policies and the `Referer` header they produce. |
| `decode(bytes, TextKind, default_encoding) -> Decoded` | `text` and `encoding`. `TextKind` is `PlainText`, `Css` or `Xml`. |

```rust
use webdata::{decode, is_same_origin, ContentType, TextKind, Url};

let url = Url::parse_with_base("../img/logo.png", "https://example.com/docs/page.html").unwrap();
assert_eq!(url.as_str(), "https://example.com/img/logo.png");
assert!(is_same_origin(url.as_str(), "https://example.com:443/"));

let content_type = ContentType::parse("Text/CSS; charset=\"utf-8\"").unwrap();
assert_eq!((content_type.essence(), content_type.charset()), ("text/css", Some("utf-8")));

let decoded = decode(b"@charset \"utf-8\";\nb::after { content: \"\xc3\xa9\" }", TextKind::Css, "windows-1252");
assert_eq!(decoded.encoding, "UTF-8");
```

HTML is not decoded here: finding an HTML document's `<meta charset>` needs the HTML tokenizer, which is in a crate above this one (it registers itself with `MetaCharsetParser::setFactory`).

**Threading.** The engine's strings are not shared between threads and its registries are built on first use, so every call runs on the process's one engine thread ([`margen_wtf::engine`](../margen-wtf/README.md#the-engine-thread)), which every Margen crate shares. You can call the functions from any thread; calls are serialized.

## What C++ it compiles

29 `.cpp` files, listed in [native/sources.txt](native/sources.txt), plus the bridge between Rust and C++, [shim/webdata_ffi.cpp](shim/webdata_ffi.cpp).

These files live here and nowhere else, and are edited here. They were moved from the crates that held them before this one existed (the origin family and most headers from `domtree`, some headers from `cssparse`) and from `webkit/`. The crates above reach the headers through this crate's include root. [native/forwarding.tsv](native/forwarding.tsv) lists the `<WebCore/X.h>` names that other code uses for the headers, and [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKit. The plan, with the full list and what stays out, is [docs/plans/webdata.md](../../../docs/plans/webdata.md).

`native/generated/WebCore/DerivedSources/HTTPHeaderNames.cpp` is generated from `webkit/Source/WebCore/platform/network/HTTPHeaderNames.in` by `create-http-header-name-table` (next to it) with gperf 3.1, and committed so that building needs neither Python nor gperf. After changing the name list, regenerate both `HTTPHeaderNames.cpp` and `HTTPHeaderNames.h` in a scratch directory (`python3 create-http-header-name-table HTTPHeaderNames.in gperf`) and copy them into `native/generated/WebCore/DerivedSources/`.

## Dependencies

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../margen-wtf/README.md): WTF (with the URL parser), PAL's text codecs, WebCore's `config.h`, the per-thread data and the common atom strings |
| Build | [`margen-build`](../margen-build/README.md), `cc` |
| System libraries | Those of `margen-wtf` (GLib, ICU) |

Crates that use it: [`resload`](../../support/resload/README.md), [`cssparse`](../../cssparse/README.md) and [`domtree`](../../domtree/README.md), and through them `textshape`, `imgcodec`, `htmlparse`, `markdom` and `svgdom`.

## Build and test

```bash
cargo test -p webdata
```

Setup (clang 20 and the GLib, ICU, HarfBuzz and libxml2 development packages) is described once, in [CONTRIBUTING.md](../../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../../scripts/margen-build).

Tests: [tests/numbers_dates.rs](tests/numbers_dates.rs) (4 tests: `Decimal` arithmetic, rounding and comparison, parsing and serialising each date and time input type, converting their values to and from numbers, reading LDML patterns; through a test-only library in [tests/fixture](tests/fixture)); [tests/values.rs](tests/values.rs) (13 tests: URL parts, invalid URLs, relative references, origin serialization, same-origin, same-site, registrable domains and trustworthy origins, requests, display and scheme rules, MIME classification, `Content-Type` values and HTTP tokens, referrer policies, text decoding, calls from many threads). `cargo test` also runs the documentation example in `src/lib.rs`.

## Status

New. Builds and passes its tests on its own, on top of `margen-wtf`.

Not here, on purpose (details in the plan and [docs/STUBS.md](../../../docs/STUBS.md)):

- **A host-supplied MIME type table.** Looking up a MIME type from a file extension, and back, uses a fixed table of about fifty common web types (`platform/margen/MIMETypeRegistryMargen.cpp`), because WebKitGTK reads the system's shared-mime-info database and a crate does no I/O. A host cannot add types yet.
- **Subresource Integrity hashes:** `resload` computes and checks them, with the SHA-2 that `margen-wtf` carries.
- **Public suffixes.** Margen carries no public suffix list (`platform/margen/PublicSuffixStoreMargen.cpp`): the registrable domain of a name is its last two labels, so `example.co.uk` and `other.co.uk` count as the same site.
- **The CORS response check** is installed by the loading code (`registerCrossOriginAccessControl()` in `domtree`); used on its own, `SecurityOrigin` refuses every response.
