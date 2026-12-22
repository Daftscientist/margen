/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/webdata.h: the C functions of the . crate.
 *
 * Web value types: URL parsing, origins and their relations, the security policy of URL schemes, registrable
 * domains, MIME types and Content-Type values, HTTP tokens, referrer policies and text decoding
 * (shim/webdata_ffi.cpp).
 *
 * Strings returned as `char*` (as results or through `char**` out parameters) are UTF-8 with their length
 * next to them; free them with margen_webdata_string_free().
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_WEBDATA_H
#define MARGEN_WEBDATA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Frees a string returned by a margen_webdata_* function. */
void margen_webdata_string_free(char* string);

/*
 * Parses `input` against `base` (an absolute URL; empty for none). Returns whether the result is a valid URL.
 * `part` selects what is returned in `out`: 0 the whole URL, 1 the scheme, 2 the user name, 3 the password, 4 the
 * host, 5 the port (empty when the URL has none or it is the scheme's default), 6 the path, 7 the query (without
 * "?"), 8 the fragment (without "#"). An absent query or fragment comes back as the empty string; `present` tells
 * it apart from an empty one.
 */
bool margen_webdata_url_part(const char* base, size_t base_length, const char* input, size_t input_length, uint32_t part, char** out, size_t* out_length, bool* present);

/*
 * The origin of `url`, serialized as the HTML Standard does ("null" for an opaque origin). `opaque` tells whether it is.
 */
char* margen_webdata_origin_serialization(const char* url, size_t length, bool* opaque, size_t* out_length);

/*
 * How the origin of URL `a` relates to `b`. `relation`: 0 same origin (the origins of both URLs, HTML Standard "same
 * origin"), 1 same site (scheme and registrable domain), 2 `a`'s origin may request the URL `b` without CORS (same
 * scheme, host and port, or an origin access allowlist entry), 3 `a`'s origin may display the URL `b` (in a frame or
 * image).
 */
bool margen_webdata_origin_relation(const char* a, size_t a_length, const char* b, size_t b_length, uint32_t relation);

/*
 * Whether the URL's origin is potentially trustworthy (https, wss, file, localhost and loopback addresses, ...).
 */
bool margen_webdata_is_potentially_trustworthy(const char* url, size_t length);

/*
 * The registrable domain of the URL's host ("example.co" for "https://a.b.example.co/"); empty when there is none.
 */
char* margen_webdata_registrable_domain(const char* url, size_t length, size_t* out_length);

/*
 * URL scheme rules (LegacySchemeRegistry). `rule`: 0 secure, 1 local, 2 no access (its documents get opaque origins),
 * 3 display isolated, 4 CORS enabled.
 */
bool margen_webdata_scheme_has_rule(const char* scheme, size_t length, uint32_t rule);

/*
 * MIME types (MIMETypeRegistry). `kind`: 0 an image type the engine decodes, 1 a JavaScript type, 2 a JSON type,
 * 3 a style sheet type, 4 a font type, 5 an XML type, 6 a text type, 7 an image, video or SVG type.
 */
bool margen_webdata_mime_type_is(const char* type, size_t length, uint32_t kind);

/*
 * Content-Type values (ParsedContentType, the MIME Sniffing Standard's parser). Returns false when the value is not
 * a valid MIME type. `part`: 0 the essence (type/subtype, lowercased), 1 the charset parameter, 2 the whole value
 * serialized; any other value names a parameter: `parameter` holds its name, lowercase (the parser lowercases names).
 */
bool margen_webdata_content_type_part(const char* value, size_t length, uint32_t part, const char* parameter, size_t parameter_length, char** out, size_t* out_length);

/*
 * Whether `token` is a valid HTTP token (RFC 7230), as header names and MIME type parts must be.
 */
bool margen_webdata_is_http_token(const char* token, size_t length);

/*
 * Referrer policies. Parses a Referrer-Policy header value; returns false when no policy in it is known. `policy`
 * is a WebCore::ReferrerPolicy value.
 */
bool margen_webdata_parse_referrer_policy(const char* value, size_t length, uint8_t* policy);

/*
 * The Referer header a request for `url` made from the page `referrer` carries under `policy` (empty: none).
 */
char* margen_webdata_referrer_for_request(uint8_t policy, const char* url, size_t url_length, const char* referrer, size_t referrer_length, size_t* out_length);

/*
 * Text decoding (TextResourceDecoder over PAL's codecs). Decodes `bytes` as a whole resource of `kind` (0 plain
 * text, 1 CSS, 2 XML), starting from `defaultEncoding` (a label such as "windows-1252"; empty or unknown: windows-1252;
 * XML always starts from UTF-8).
 * A byte order mark, a CSS @charset rule or an XML encoding declaration overrides the default, as in the engine.
 * The name of the encoding finally used is returned in `encoding`.
 */
char* margen_webdata_decode(const uint8_t* bytes, size_t length, uint8_t kind, const char* default_encoding, size_t default_encoding_length, char** encoding, size_t* encoding_length, size_t* out_length);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_WEBDATA_H */
