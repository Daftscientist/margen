# Plan: `webdata`

> Written on 2026-12-17, when the crate was created (branch `agent/webdata-crate`), from the tree after the crates became the source (#71) and after the security-origin preparation (#82). Later decisions in [ROADMAP.md](../ROADMAP.md) and [DECISIONS.md](../DECISIONS.md) take precedence.

## Purpose

`webdata` answers questions about the values the web is made of, without loading anything and without a document:

- **URLs.** Parsing and resolving them is WTF's (`margen-wtf`); `webdata` adds the rules the engine applies to them: which schemes are secure, local, isolated or CORS-enabled (`LegacySchemeRegistry`), what a blob URL's origin is (`BlobURL`), the registrable domain of a host (`PublicSuffixStore`, `RegistrableDomain`) and the site of an origin (`Site`).
- **Origins.** `SecurityOrigin` and `SecurityOriginData`: an origin from a URL, its serialization, same-origin, same-site and same-origin-domain comparisons, whether one origin may request or display a URL, whether it is potentially trustworthy. The security policy that goes with them: `SecurityPolicy` (referrer headers, local-load policy, the origin access allowlist), `OriginAccessPatterns`, `OriginAccessEntry`, `UserContentURLPattern`, `SecurityOriginPolicy`.
- **MIME types and content types.** `MIMETypeRegistry` (which types are images, scripts, JSON, style sheets, fonts, XML, text), `ContentType`, and `ParsedContentType` (the MIME Sniffing Standard's parser of `Content-Type` values).
- **HTTP value syntax.** The HTTP header name table (`HTTPHeaderNames`, generated), `HTTPHeaderMap`, the token and header value parsers (`HTTPParsers`, `HTTPHeaderField`, `RFC7230`), and referrer policies (`ReferrerPolicy`).
- **Text decoding of resources.** `TextResourceDecoder`, which picks the encoding of a text resource (byte order mark, CSS `@charset`, XML declaration, `<meta charset>` through an interface, the default) and decodes it with PAL's codecs. The codecs and the encoding registry are already in `margen-wtf`; `webdata` adds the decoder and PAL's encoding detector (`TextEncodingDetector`).
- **Two pieces of WebCore's base that every crate above needs and nothing below uses:** the per-process identifier (`ProcessIdentifier`, `ProcessQualified`), which opaque origins carry, and WebCore's log channels (`Logging.h`, `Logging.cpp`).

## Position

| Below it | Above it |
|---|---|
| `margen-wtf` only | `cssparse` (and through it `htmlparse`), `domtree`, `markdom`, `svgdom`, and later `resload` |

It sits in the Values layer of [ARCHITECTURE.md](../ARCHITECTURE.md), next to `webnames` and `gfxtypes`, and needs neither. `cssparse` depends on it because headers it uses (`ReferrerPolicy.h`, `ProcessIdentifier.h`, `HTTPHeaderMap.h`, `ContentType.h`, `Logging.h`) are `webdata`'s: each file belongs to the lowest crate that needs it. `domtree` depends on it directly because its C++ calls origins, scheme rules, MIME checks and the decoder.

## What it takes and gives

| Takes | Gives |
|---|---|
| URL strings | Parsed URLs and their parts; origins and how two origins relate; the registrable domain |
| A scheme | The rules the engine applies to it |
| A MIME type or a `Content-Type` value | Its classification; its essence, charset and parameters |
| Bytes, a resource kind and a default encoding | The text, and the encoding that was used |
| A referrer policy, a URL and the page's URL | The `Referer` header value |

The Rust API is in `crates/internal/webdata/src/lib.rs`; the crate's [README](../../crates/internal/webdata/README.md) lists it. Results are plain Rust values.

## The files it takes

58 files, 26 of them translation units. Every file was moved with `git mv`; `native/PROVENANCE.tsv` records where each came from.

| From | Files |
|---|---|
| `domtree` (sources and headers) | `dom/SecurityOrigin`, `dom/SecurityOriginData.cpp` with `platform/network/SecurityOriginData.h`, `dom/SecurityOriginHash.h`, `dom/SecurityPolicy`, `dom/OriginAccessPatterns`, `dom/OriginAccessEntry`, `dom/SecurityOriginPolicy`, `dom/UserContentURLPattern` |
| `domtree` (headers whose sources were unclaimed) | `fileapi/BlobURL.h`, `platform/LegacySchemeRegistry.h`, `platform/PublicSuffixStore.h`, `platform/PublicSuffix.h`, `platform/RegistrableDomain.h`, `platform/Site.h`, `platform/MIMETypeRegistry.h`, `platform/network/ParsedContentType.h`, `platform/network/HTTPParsers.h`, `platform/text/TextResourceDecoder.h`, `loader/cache/RequestOrigin.h` |
| `cssparse` (headers) | `platform/ProcessIdentifier.h`, `platform/ProcessQualified.h`, `platform/ReferrerPolicy.h`, `platform/ContentType.h`, `platform/Logging.h`, `platform/network/StoredCredentialsPolicy.h`, `platform/network/HTTPHeaderMap.h`, generated `HTTPHeaderNames.h` and `WebCoreLogDefinitions.h` |
| `webkit/` (unclaimed) | the `.cpp` files of the headers above (`BlobURL`, `LegacySchemeRegistry`, `PublicSuffixStore`, `Site`, `MIMETypeRegistry`, `ContentType`, `ProcessIdentifier`, `ReferrerPolicy`, `ParsedContentType`, `HTTPParsers`, `HTTPHeaderMap`, `TextResourceDecoder`, `Logging`), plus `platform/margen/PublicSuffixStoreMargen.cpp`, `platform/network/HTTPHeaderField`, `platform/network/RFC7230`, `platform/text/MetaCharsetParser`, `PAL/pal/text/TextEncodingDetector.h` and `TextEncodingDetectorICU.cpp` |
| Generated here | `HTTPHeaderNames.cpp`, from `webkit/Source/WebCore/platform/network/HTTPHeaderNames.in` by `create-http-header-name-table` with gperf 3.1 (the header it generates is byte-identical to the one `cssparse` held) |

`RequestOrigin.h` is the interface the resource cache sees an origin through. `SecurityOrigin` implements it, so the interface must sit at or below `SecurityOrigin`; it keeps its `loader/cache/` path.

## Cuts made

1. **The CORS response check.** `SecurityOrigin::passesAccessControlCheckForResponse` (the `RequestOrigin` operation the resource cache calls) called `passesAccessControlCheck` in `dom/CrossOriginAccessControl.cpp`, which needs `ResourceResponse` and the loader. It now calls a check that the loading code installs with `SecurityOrigin::setAccessControlResponseCheck`; `registerCrossOriginAccessControl()` (in `CrossOriginAccessControl.cpp`) installs the same function with the same disabler, from `registerEngineDOMLayers()`. Without it the check fails, so nothing is let through by accident. This follows the blob-origin resolver that #82 added.
2. **`parseClearSiteDataHeader`** took a `ResourceResponse`. It now takes the header value and the response URL; its two callers (`DocumentLoader.cpp`, `SubresourceLoader.cpp`) pass `response.httpHeaderField(HTTPHeaderName::ClearSiteData)` and `response.url()`. That was the only use of `ResourceResponse` in `HTTPParsers.cpp`.
3. **`SecurityPolicy.h`** included `FetchOptions.h` for the `ReferrerPolicy` enum only; it includes `ReferrerPolicy.h`.

#82 had already removed the other upward edges of the origin family (the blob registry lookups in `SecurityOrigin` and `BlobURL`, `SecurityOriginData::fromBrowsingContext`, the settings include in `MIMETypeRegistry.cpp`).

## What stays out, and why

| Code | Where it stays | Why |
|---|---|---|
| `dom/CrossOriginAccessControl`, `CrossOriginPreflightResultCache` | `domtree` | Builds and checks CORS requests: needs `ResourceRequest`, `ResourceResponse`, `CachedResourceRequest` and the document's origin. Belongs with loading (`resload` / `pagerun`). |
| Request and response values: `ResourceRequestBase`, `ResourceResponseBase`, `ResourceErrorBase`, `NetworkLoadMetrics`, `FormData`, `BlobData`, `CertificateInfo` | `domtree`, `cssparse` (headers), `webkit/` | They describe loads, and `ResourceRequestBase` carries `FormData`, which reaches the blob registry and files. They go to `resload` with the rest of loading. [resload.md](resload.md) proposed them for `webdata`; see [DECISIONS.md](../DECISIONS.md), 2026-12-17 "webdata, the web value types crate". |
| `fileapi/URLKeepingBlobAlive`, `ThreadableBlobRegistry`, `Blob`, `File` | `domtree`, `webkit/` | The blob registry is resource state, filled by loads. |
| `platform/network/ResourceCryptographicDigest` (Subresource Integrity hashes) | `domtree` (header), `webkit/` | Hashing needs PAL's `CryptoDigest`, whose implementations need a crypto library (libgcrypt, OpenSSL or CommonCrypto); none is in the build. Its three symbols stay undefined (see [STUBS.md](../STUBS.md)). |
| The extension-to-type half of `MIMETypeRegistry` (`mimeTypeForExtension`, `preferredExtensionForMIMEType`, `extensionsForMIMEType`, `isApplicationPluginMIMEType`) | not built | The GTK implementation (`platform/xdg/MIMETypeRegistryXdg.cpp`) reads the system's shared-mime-info database, which is I/O. A host should answer it; see [STUBS.md](../STUBS.md). |
| `platform/text/HTMLMetaCharsetParser` | `webkit/` | Finding `<meta charset>` runs the HTML tokenizer. It registers itself with `MetaCharsetParser::setFactory`; until something registers, `TextResourceDecoder` must not be used for HTML (the Rust API does not offer it). |
| `platform/network/DataURLDecoder` | `webkit/` | Decodes `data:` URLs for the loader, asynchronously on a work queue. Nothing in the crates needs it yet; its synchronous decoding could move here when something does. |

## Status

- Builds and passes its tests on its own (`margen-build webdata`: 13 tests and the documentation example).
- `domtree`, `markdom` and `svgdom` still fail to link, on 169, 171 and 169 undefined symbols instead of 192, 194 and 192 (release, `margen-build`, 2026-12-17). The 23 symbols that went are the scheme registry, public suffix, site, blob URL origin, MIME, content type, referrer policy, HTTP header name and header map, process identifier and text decoder symbols, and the two response accessors the old CORS call reached. No symbol was added.
- What is left of the link errors belongs to `resload` (the resource cache, requests and responses, blobs and files, Subresource Integrity), `gfxtypes`, `textshape` and the localized strings.

## Left to do

- When `resload` exists, `RequestOrigin.h` can stay here (it is the origin's interface) and `CrossOriginAccessControl` can move to the loading crate.
- `margen-wtf` declares no `<pal/text/TextCodec.h>` or `<pal/text/TextEncodingRegistry.h>` forwarding names, so in the crate build `TextResourceDecoder.cpp` falls back to including those two headers by file name (the whole-engine build keeps WebKit's spelling). When `margen-wtf` adds the names, drop the fallback.
- `Logging.h` and `Logging.cpp` are WebCore-wide; `margen-wtf` (which already holds the other WebCore globals) is their better home once it takes them.
