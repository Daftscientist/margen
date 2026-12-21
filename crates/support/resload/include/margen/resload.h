/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * margen/resload.h: the C functions of the . crate.
 *
 * WebKit's resource loading values: requests and responses with their header maps and cache rules, form data
 * encoding, integrity metadata and digests, data: URLs, Content-Range values, and the memory cache with the
 * cached resources it holds (raw resources and images) (shim/resload_ffi.cpp).
 *
 * Text crosses as UTF-8. Strings come back allocated by this crate, with their length next to them; free them
 * with margen_resload_string_free(). Byte buffers are freed with margen_resload_bytes_free(). Header maps cross
 * as "name\0value\0name\0value\0...". Every function runs on the engine thread (margen_wtf::engine): the
 * engine's strings are not shared between threads and the memory cache belongs to the main thread.
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_RESLOAD_H
#define MARGEN_RESLOAD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==== Handles =============================================================================================== */

/*
 * Opaque handles to engine objects. The engine C++ that implements these functions gives each handle its
 * engine type before including this header (and defines MARGEN_RESLOAD_HANDLE_TYPES), so the compiler checks the
 * definitions with the real types.
 */
#ifndef MARGEN_RESLOAD_HANDLE_TYPES
typedef struct margen_resload_request margen_resload_request;
typedef struct margen_resload_response margen_resload_response;
typedef struct margen_resload_form_data margen_resload_form_data;
typedef struct margen_resload_resource margen_resload_resource;
typedef struct margen_resload_image_client margen_resload_image_client;
typedef struct margen_resload_client margen_resload_client;
#endif

/* ==== Functions ============================================================================================= */

/* Frees a string returned by a margen_resload_* function. */
void margen_resload_string_free(char* string);

/* Frees a byte buffer returned by a margen_resload_* function. */
void margen_resload_bytes_free(uint8_t* bytes);

/* One entry of a form data set, for margen_resload_form_data_encode(). */
typedef struct margen_resload_form_entry {
    const char* name;
    size_t name_len;
    /* The string value, or for a file the file name. */
    const char* value;
    size_t value_len;
    bool is_file;
    /*
     * For a file: its content type (empty for application/octet-stream) and the path its contents are read from
     * (empty for none).
     */
    const char* content_type;
    size_t content_type_len;
    const char* path;
    size_t path_len;
} margen_resload_form_entry;

margen_resload_request* margen_resload_request_new(const char* url, size_t length);

void margen_resload_request_free(margen_resload_request* request);

/*
 * `part`: 0 the URL, 1 the method, 2 the Referer header, 3 the Origin header, 4 the Content-Type header, 5 the
 * User-Agent header, 6 the first party for cookies, 7 the cache partition.
 */
char* margen_resload_request_get(const margen_resload_request* request, uint32_t part, size_t* length);

/*
 * `part` as for margen_resload_request_get(); 7 is read-only. An empty value clears the header.
 */
void margen_resload_request_set(margen_resload_request* request, uint32_t part, const char* utf8, size_t length);

/*
 * The value of header `name` (any case); `present` tells an absent header from an empty one.
 */
char* margen_resload_request_header(const margen_resload_request* request, const char* name, size_t name_length, bool* present, size_t* length);

/*
 * `mode`: 0 set (replacing any value), 1 add (appending ", value" to an existing one), 2 remove.
 */
void margen_resload_request_change_header(margen_resload_request* request, uint32_t mode, const char* name, size_t name_length, const char* value, size_t value_length);

char* margen_resload_request_headers(const margen_resload_request* request, size_t* length);

uint8_t margen_resload_request_cache_policy(const margen_resload_request* request);

void margen_resload_request_set_cache_policy(margen_resload_request* request, uint8_t policy);

/*
 * Whether the request carries a validator (If-Modified-Since, If-None-Match, If-Range, ...).
 */
bool margen_resload_request_is_conditional(const margen_resload_request* request);

void margen_resload_request_make_unconditional(margen_resload_request* request);

bool margen_resload_request_equal(const margen_resload_request* a, const margen_resload_request* b);

/*
 * Sets the request body to the form data (shared, not copied), or clears it for null.
 */
void margen_resload_request_set_body(margen_resload_request* request, margen_resload_form_data* body);

/*
 * The request body without file contents; `present` is false when the request has no body.
 */
uint8_t* margen_resload_request_body(const margen_resload_request* request, bool* present, size_t* length);

/*
 * The request a redirect `response` to `request` leads to (Fetch, "HTTP-redirect fetch"): the Location URL resolved
 * against the response URL, a POST turned into a GET for 301/302 and a non-HEAD into a GET for 303.
 */
margen_resload_request* margen_resload_request_redirected(const margen_resload_request* request, const margen_resload_response* response, bool clear_referrer_on_https_to_http);

margen_resload_response* margen_resload_response_new(const char* url, size_t url_length, const char* mime_type, size_t mime_type_length, int64_t expected_length, const char* encoding, size_t encoding_length);

void margen_resload_response_free(margen_resload_response* response);

void margen_resload_response_set_status(margen_resload_response* response, int32_t code, const char* text, size_t text_length);

int32_t margen_resload_response_status(const margen_resload_response* response);

/*
 * `part`: 0 the URL, 1 the MIME type, 2 the text encoding name, 3 the status text, 4 the suggested file name (from
 * Content-Disposition), 5 the Content-Range header as the engine parsed and serializes it (empty when invalid).
 */
char* margen_resload_response_get(const margen_resload_response* response, uint32_t part, size_t* length);

int64_t margen_resload_response_expected_content_length(const margen_resload_response* response);

char* margen_resload_response_header(const margen_resload_response* response, const char* name, size_t name_length, bool* present, size_t* length);

/*
 * `mode`: 0 set, 1 add.
 */
void margen_resload_response_change_header(margen_resload_response* response, uint32_t mode, const char* name, size_t name_length, const char* value, size_t value_length);

char* margen_resload_response_headers(const margen_resload_response* response, size_t* length);

/*
 * `flag`: 0 successful (2xx), 1 a redirection (301, 302, 303, 307, 308), 2 an attachment (Content-Disposition), and
 * the Cache-Control directives 3 no-cache, 4 no-store, 5 public, 6 must-revalidate, 7 immutable.
 */
bool margen_resload_response_flag(const margen_resload_response* response, uint32_t flag);

/*
 * Cache-Control max-age in seconds; `present` is false without one.
 */
double margen_resload_response_max_age(const margen_resload_response* response, bool* present);

/*
 * How long the response is fresh for, in seconds (RFC 9111 section 4.2.1, with the heuristic of section 4.2.2), given
 * when it was received (seconds since the Unix epoch).
 */
double margen_resload_response_freshness_lifetime(const margen_resload_response* response, double received_at);

/*
 * The request header values the response's Vary header names, as "name\0value\0..."; empty when the response is
 * not reusable for another request (Vary: *).
 */
char* margen_resload_varying_request_headers(const margen_resload_request* request, const margen_resload_response* response, bool* reusable, size_t* length);

/*
 * Whether `request` sends the same values for the headers `response` varies on as `original` did.
 */
bool margen_resload_varying_request_headers_match(const margen_resload_request* original, const margen_resload_response* response, const margen_resload_request* request);

char* margen_resload_sanitize_suggested_filename(const char* name, size_t name_length, size_t* length);

/*
 * Encodes a form data set. `kind`: 0 application/x-www-form-urlencoded, 1 text/plain, 2 multipart/form-data.
 */
margen_resload_form_data* margen_resload_form_data_encode(const margen_resload_form_entry* entries, size_t count, const char* encoding, size_t encoding_length, uint32_t kind);

margen_resload_form_data* margen_resload_form_data_from_bytes(const uint8_t* bytes, size_t length);

void margen_resload_form_data_release(margen_resload_form_data* form_data);

/*
 * The encoded bytes, without the contents of files.
 */
uint8_t* margen_resload_form_data_flatten(const margen_resload_form_data* form_data, size_t* length);

/*
 * The multipart boundary; empty unless the data is multipart/form-data.
 */
char* margen_resload_form_data_boundary(const margen_resload_form_data* form_data, size_t* length);

/*
 * The length of the body as sent, file contents included.
 */
uint64_t margen_resload_form_data_length(const margen_resload_form_data* form_data);

/*
 * Parses an integrity attribute into "algorithm\0base64 digest\0..." for the hash expressions the engine supports;
 * `none` is true when the attribute holds no valid metadata (every resource then matches).
 */
char* margen_resload_parse_integrity(const char* metadata, size_t metadata_length, bool* none, size_t* length);

/*
 * The digest of `bytes` with an integrity hash function (0: SHA-256, 1: SHA-384, 2: SHA-512), as Subresource
 * Integrity and Content Security Policy hash sources compute it.
 */
uint8_t* margen_resload_digest(uint32_t algorithm, const uint8_t* bytes, size_t byte_length, size_t* length);

/*
 * Decodes a data: URL. Returns the body, or null when the URL is not a valid data: URL; `mediaType` gets
 * "mime type\0charset\0content type\0".
 */
uint8_t* margen_resload_decode_data_url(const char* url, size_t url_length, char** media_type, size_t* media_type_length, size_t* length);

bool margen_resload_parse_content_range(const char* value, size_t value_length, int64_t* first, int64_t* last, int64_t* instance_length);

/*
 * A raw resource (a fetch() or XMLHttpRequest load, in the engine) for `request`, requested by a document of origin
 * `documentOrigin`. The resource is pending until margen_resload_resource_finish().
 */
margen_resload_resource* margen_resload_resource_new(const margen_resload_request* request, const char* document_origin, size_t document_origin_length);

/*
 * An image resource (CachedImage) for `request`, requested by a document of origin `documentOrigin`, pending until
 * margen_resload_resource_finish(). No image layer is installed in this crate, so the image's bytes never become a drawable
 * image.
 */
margen_resload_resource* margen_resload_image_new(const margen_resload_request* request, const char* document_origin, size_t document_origin_length);

/*
 * The size of an image resource as an element without a renderer asks for it. `what`: 0 the used size at the zoom
 * multiplier `factor` (CachedImage::imageSize), 1 the unclamped intrinsic size at the density `factor`
 * (CachedImage::unclampedImageSize with multiplier 1). False for a resource that is not an image.
 */
bool margen_resload_image_size(const margen_resload_resource* resource, uint32_t what, float factor, float* width, float* height);

/*
 * `flag`: 0 the image has content (CachedImage::hasImage), 1 it has an image to draw (CachedImage::image() is not null),
 * 2 it would draw the broken-image icon. False for a resource that is not an image.
 */
bool margen_resload_image_flag(const margen_resload_resource* resource, uint32_t flag);

margen_resload_image_client* margen_resload_image_client_new(void);

void margen_resload_image_client_release(margen_resload_image_client* client);

/*
 * False, and nothing happens, when the resource is not an image.
 */
bool margen_resload_image_client_attach(margen_resload_resource* resource, margen_resload_image_client* client, bool attach);

/*
 * `what`: 0 how many times the image told the client it changed, 1 how many times it reported it finished loading.
 */
uint64_t margen_resload_image_client_count(const margen_resload_image_client* client, uint32_t what);

void margen_resload_resource_release(margen_resload_resource* resource);

/*
 * Delivers `response` and `body` to the resource as a load would, and finishes it. There is no loader (the loader is
 * above this crate): CachedRawResource::responseReceived() reads the loader's identifier and then tells raw clients of
 * the response, so the response goes through margen_resload_resource's handling, which records it and its time.
 */
void margen_resload_resource_finish(margen_resload_resource* resource, const margen_resload_response* response, const uint8_t* body, size_t body_length);

/*
 * `part`: 0 the URL, 1 the response MIME type, 2 the response status text.
 */
char* margen_resload_resource_get(const margen_resload_resource* resource, uint32_t part, size_t* length);

/*
 * The body the resource holds; `present` is false when it holds none.
 */
uint8_t* margen_resload_resource_body(const margen_resload_resource* resource, bool* present, size_t* length);

/*
 * `what`: 0 the encoded size (its body), 1 the size the cache counts for it, 2 the number of clients.
 */
uint64_t margen_resload_resource_size(const margen_resload_resource* resource, uint32_t what);

/*
 * `flag`: 0 in the memory cache, 1 loaded, 2 an error occurred, 3 a CORS-same-origin load, 4 cross-origin, 5 expired.
 */
bool margen_resload_resource_flag(const margen_resload_resource* resource, uint32_t flag);

/*
 * Whether the resource's body matches an integrity attribute (Subresource Integrity, "does response match
 * metadataList").
 */
bool margen_resload_resource_matches_integrity(const margen_resload_resource* resource, const char* metadata, size_t metadata_length);

/*
 * Clients: while a resource has one it is live (a page uses it) and the cache does not evict it.
 */
margen_resload_client* margen_resload_client_new(void);

void margen_resload_client_release(margen_resload_client* client);

void margen_resload_client_attach(margen_resload_resource* resource, margen_resload_client* client, bool attach);

/*
 * `what`: 0 how many times the resource reported it finished, 1 how many body bytes it delivered.
 */
uint64_t margen_resload_client_count(const margen_resload_client* client, uint32_t what);

bool margen_resload_cache_add(margen_resload_resource* resource);

void margen_resload_cache_remove(margen_resload_resource* resource);

/*
 * The resource the cache holds for `request` (its URL without fragment, and its cache partition); null for none. The
 * pointer identifies the resource and is not a reference.
 */
const margen_resload_resource* margen_resload_cache_lookup(const margen_resload_request* request);

/*
 * The bytes the cache counts: live (used by a page) plus dead.
 */
uint64_t margen_resload_cache_size(void);

void margen_resload_cache_set_capacities(uint32_t min_dead_bytes, uint32_t max_dead_bytes, uint32_t total_bytes);

/*
 * `what`: 0 prune dead resources down to the dead capacity, 1 prune dead resources down to `bytes`, 2 evict every
 * resource.
 */
void margen_resload_cache_prune(uint32_t what, uint32_t bytes);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_RESLOAD_H */
