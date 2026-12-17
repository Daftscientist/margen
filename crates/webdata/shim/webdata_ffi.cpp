// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebKit's web value types: URL parsing, security origins, URL scheme rules, registrable domains, MIME
// type checks, Content-Type parsing, referrer policies and text decoding. Text crosses the boundary as UTF-8;
// strings come back in buffers allocated with malloc that the caller frees with margen_webdata_string_free().
//
// The engine's strings are not shared between threads and its registries are built lazily on first use, so the Rust
// side calls every function here on one engine thread (src/lib.rs).
#include "config.h"
#include "CommonAtomStrings.h"
#include "HTTPParsers.h"
#include "LegacySchemeRegistry.h"
#include "MIMETypeRegistry.h"
#include "OriginAccessPatterns.h"
#include "ParsedContentType.h"
#include "ReferrerPolicy.h"
#include "RegistrableDomain.h"
#include "SecurityOrigin.h"
#include "SecurityPolicy.h"
#include "TextResourceDecoder.h"
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <span>
#include <wtf/MainThread.h>
#include <wtf/URL.h>
#include <wtf/text/CString.h>
#include <wtf/text/StringView.h>
#include <wtf/text/WTFString.h>

using namespace WebCore;

namespace {

String fromUTF8(const char* utf8, size_t length)
{
    return String::fromUTF8(std::span { reinterpret_cast<const char8_t*>(utf8), length });
}

char* copyOut(const String& string, size_t* length)
{
    auto utf8 = string.utf8();
    auto* out = static_cast<char*>(std::malloc(utf8.length() + 1));
    RELEASE_ASSERT(out);
    std::memcpy(out, utf8.data(), utf8.length());
    out[utf8.length()] = 0;
    *length = utf8.length();
    return out;
}

URL parseURL(const char* utf8, size_t length)
{
    return URL { fromUTF8(utf8, length) };
}

Ref<SecurityOrigin> originOf(const char* url, size_t length)
{
    return SecurityOrigin::create(parseURL(url, length));
}

} // namespace

extern "C" {

// Runs once, on the thread that becomes the engine's main thread.
void margen_webdata_initialize()
{
    static std::once_flag once;
    std::call_once(once, [] {
        WTF::initializeMainThread();
        initializeCommonAtomStrings();
    });
}

void margen_webdata_string_free(char* string)
{
    std::free(string);
}

// URLs (WTF's URL parser, which implements the URL Standard).

// Parses `input` against `base` (an absolute URL; empty for none). Returns whether the result is a valid URL.
// `part` selects what is returned in `out`: 0 the whole URL, 1 the scheme, 2 the user name, 3 the password, 4 the
// host, 5 the port (empty when the URL has none or it is the scheme's default), 6 the path, 7 the query (without
// "?"), 8 the fragment (without "#"). An absent query or fragment comes back as the empty string; `present` tells
// it apart from an empty one.
bool margen_webdata_url_part(const char* base, size_t baseLength, const char* input, size_t inputLength, uint32_t part, char** out, size_t* outLength, bool* present)
{
    URL url = baseLength ? URL { URL { fromUTF8(base, baseLength) }, fromUTF8(input, inputLength) } : parseURL(input, inputLength);
    *present = true;
    String value;
    switch (part) {
    case 0:
        value = url.string();
        break;
    case 1:
        value = url.protocol().toString();
        break;
    case 2:
        value = url.user();
        break;
    case 3:
        value = url.password();
        break;
    case 4:
        value = url.host().toString();
        break;
    case 5:
        if (auto port = url.port())
            value = String::number(*port);
        else
            *present = false;
        break;
    case 6:
        value = url.path().toString();
        break;
    case 7:
        *present = url.hasQuery();
        value = url.query().toString();
        break;
    case 8:
        *present = url.hasFragmentIdentifier();
        value = url.fragmentIdentifier().toString();
        break;
    default:
        *present = false;
        break;
    }
    *out = copyOut(value, outLength);
    return url.isValid();
}

// Origins (SecurityOrigin).

// The origin of `url`, serialized as the HTML Standard does ("null" for an opaque origin). `opaque` tells whether it is.
char* margen_webdata_origin_serialization(const char* url, size_t length, bool* opaque, size_t* outLength)
{
    Ref origin = originOf(url, length);
    *opaque = origin->isOpaque();
    return copyOut(origin->toString(), outLength);
}

// How the origin of URL `a` relates to `b`. `relation`: 0 same origin (the origins of both URLs, HTML Standard "same
// origin"), 1 same site (scheme and registrable domain), 2 `a`'s origin may request the URL `b` without CORS (same
// scheme, host and port, or an origin access allowlist entry), 3 `a`'s origin may display the URL `b` (in a frame or
// image).
bool margen_webdata_origin_relation(const char* a, size_t aLength, const char* b, size_t bLength, uint32_t relation)
{
    Ref origin = originOf(a, aLength);
    switch (relation) {
    case 0:
        return origin->isSameOriginAs(originOf(b, bLength));
    case 1:
        return origin->isSameSiteAs(originOf(b, bLength));
    case 2:
        return origin->canRequest(parseURL(b, bLength), OriginAccessPatternsForWebProcess::singleton());
    case 3:
        return origin->canDisplay(parseURL(b, bLength), OriginAccessPatternsForWebProcess::singleton());
    default:
        return false;
    }
}

// Whether the URL's origin is potentially trustworthy (https, wss, file, localhost and loopback addresses, ...).
bool margen_webdata_is_potentially_trustworthy(const char* url, size_t length)
{
    return originOf(url, length)->isPotentiallyTrustworthy();
}

// The registrable domain of the URL's host ("example.co" for "https://a.b.example.co/"); empty when there is none.
char* margen_webdata_registrable_domain(const char* url, size_t length, size_t* outLength)
{
    RegistrableDomain domain { parseURL(url, length) };
    return copyOut(domain.isEmpty() ? emptyString() : domain.string(), outLength);
}

// URL scheme rules (LegacySchemeRegistry). `rule`: 0 secure, 1 local, 2 no access (its documents get opaque origins),
// 3 display isolated, 4 CORS enabled.
bool margen_webdata_scheme_has_rule(const char* scheme, size_t length, uint32_t rule)
{
    auto name = fromUTF8(scheme, length);
    switch (rule) {
    case 0:
        return LegacySchemeRegistry::shouldTreatURLSchemeAsSecure(name);
    case 1:
        return LegacySchemeRegistry::shouldTreatURLSchemeAsLocal(name);
    case 2:
        return LegacySchemeRegistry::shouldTreatURLSchemeAsNoAccess(name);
    case 3:
        return LegacySchemeRegistry::shouldTreatURLSchemeAsDisplayIsolated(name);
    case 4:
        return LegacySchemeRegistry::shouldTreatURLSchemeAsCORSEnabled(name);
    default:
        return false;
    }
}

// MIME types (MIMETypeRegistry). `kind`: 0 an image type the engine decodes, 1 a JavaScript type, 2 a JSON type,
// 3 a style sheet type, 4 a font type, 5 an XML type, 6 a text type, 7 an image, video or SVG type.
bool margen_webdata_mime_type_is(const char* type, size_t length, uint32_t kind)
{
    auto mimeType = fromUTF8(type, length);
    switch (kind) {
    case 0:
        return MIMETypeRegistry::isSupportedImageMIMEType(mimeType);
    case 1:
        return MIMETypeRegistry::isSupportedJavaScriptMIMEType(mimeType);
    case 2:
        return MIMETypeRegistry::isSupportedJSONMIMEType(mimeType);
    case 3:
        return MIMETypeRegistry::isSupportedStyleSheetMIMEType(mimeType);
    case 4:
        return MIMETypeRegistry::isSupportedFontMIMEType(mimeType);
    case 5:
        return MIMETypeRegistry::isXMLMIMEType(mimeType);
    case 6:
        return MIMETypeRegistry::isTextMIMEType(mimeType);
    case 7:
        return MIMETypeRegistry::isSupportedImageVideoOrSVGMIMEType(mimeType);
    default:
        return false;
    }
}

// Content-Type values (ParsedContentType, the MIME Sniffing Standard's parser). Returns false when the value is not
// a valid MIME type. `part`: 0 the essence (type/subtype, lowercased), 1 the charset parameter, 2 the whole value
// serialized; any other value names a parameter: `parameter` holds its name, lowercase (the parser lowercases names).
bool margen_webdata_content_type_part(const char* value, size_t length, uint32_t part, const char* parameter, size_t parameterLength, char** out, size_t* outLength)
{
    auto parsed = ParsedContentType::create(fromUTF8(value, length));
    if (!parsed) {
        *out = copyOut(emptyString(), outLength);
        return false;
    }
    String result;
    switch (part) {
    case 0:
        result = parsed->mimeType();
        break;
    case 1:
        result = parsed->charset();
        break;
    case 2:
        result = parsed->serialize();
        break;
    default:
        result = parsed->parameterValueForName(fromUTF8(parameter, parameterLength));
        break;
    }
    *out = copyOut(result, outLength);
    return true;
}

// Whether `token` is a valid HTTP token (RFC 7230), as header names and MIME type parts must be.
bool margen_webdata_is_http_token(const char* token, size_t length)
{
    return isValidHTTPToken(fromUTF8(token, length));
}

// Referrer policies. Parses a Referrer-Policy header value; returns false when no policy in it is known. `policy`
// is a WebCore::ReferrerPolicy value.
bool margen_webdata_parse_referrer_policy(const char* value, size_t length, uint8_t* policy)
{
    auto parsed = parseReferrerPolicy(fromUTF8(value, length), ReferrerPolicySource::HTTPHeader);
    if (!parsed)
        return false;
    *policy = static_cast<uint8_t>(*parsed);
    return true;
}

// The Referer header a request for `url` made from the page `referrer` carries under `policy` (empty: none).
char* margen_webdata_referrer_for_request(uint8_t policy, const char* url, size_t urlLength, const char* referrer, size_t referrerLength, size_t* outLength)
{
    auto referrerURL = URL { parseURL(referrer, referrerLength).strippedForUseAsReferrer().string };
    auto header = SecurityPolicy::generateReferrerHeader(static_cast<ReferrerPolicy>(policy), parseURL(url, urlLength), referrerURL, OriginAccessPatternsForWebProcess::singleton());
    return copyOut(header, outLength);
}

// Text decoding (TextResourceDecoder over PAL's codecs). Decodes `bytes` as a whole resource of `kind` (0 plain
// text, 1 CSS, 2 XML), starting from `defaultEncoding` (a label such as "windows-1252"; empty or unknown: windows-1252;
// XML always starts from UTF-8).
// A byte order mark, a CSS @charset rule or an XML encoding declaration overrides the default, as in the engine.
// The name of the encoding finally used is returned in `encoding`.
char* margen_webdata_decode(const uint8_t* bytes, size_t length, uint8_t kind, const char* defaultEncoding, size_t defaultEncodingLength, char** encoding, size_t* encodingLength, size_t* outLength)
{
    // Created from a MIME type, as the loader creates the decoder of a resource; that applies the kind's default encoding.
    auto mimeType = kind == 1 ? "text/css"_s : kind == 2 ? "text/xml"_s : "text/plain"_s;
    PAL::TextEncoding fallback { fromUTF8(defaultEncoding, defaultEncodingLength) };
    Ref decoder = TextResourceDecoder::create(mimeType, fallback);
    auto text = decoder->decodeAndFlush(std::span { bytes, length });
    *encoding = copyOut(String { decoder->encoding().name() }, encodingLength);
    return copyOut(text, outLength);
}

} // extern "C"
