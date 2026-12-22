// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebKit's resource loading values: requests and responses with their header maps and cache rules, form
// data encoding, integrity metadata and digests, data: URLs, Content-Range values, and the memory cache with the cached resources
// it holds (raw resources and images). Text crosses the boundary as UTF-8; strings and byte buffers come back allocated with malloc and the
// caller frees them with margen_resload_string_free() and margen_resload_bytes_free().
//
// Requests, responses, form data, cached resources and their clients are engine objects. The Rust side holds them as
// opaque pointers and calls every function here on the process's engine thread (margen_wtf::engine): the engine's strings are not
// shared between threads and the memory cache belongs to the main thread.
#include "config.h"
#include "CacheValidation.h"
#include "CachedImage.h"
#include "CachedImageClient.h"
#include "CachedRawResource.h"
#include "CachedRawResourceClient.h"
#include "CachedResourceRequest.h"
#include "CommonAtomStrings.h"
#include "DataURLDecoder.h"
#include "FormData.h"
#include "MemoryCache.h"
#include "NetworkLoadMetrics.h"
#include "ParsedContentRange.h"
#include "ResourceCryptographicDigest.h"
#include "ResourceLoaderOptions.h"
#include "ResourceRequest.h"
#include "ResourceResponse.h"
#include "SecurityOrigin.h"
#include "SharedBuffer.h"
#include "SubresourceIntegrity.h"
#include <array>
#include <cstdlib>
#include <cstring>
#include <pal/SessionID.h>
#include <pal/text/TextEncoding.h>
#include <span>
#include <wtf/MainThread.h>
#include <wtf/URL.h>
#include <wtf/WallTime.h>
#include <wtf/text/CString.h>
#include <wtf/text/WTFString.h>

// The handles of margen/resload.h are these engine objects (the two clients are defined below).
namespace {
class RecordingClient;
class RecordingImageClient;
}
#define MARGEN_RESLOAD_HANDLE_TYPES
typedef WebCore::ResourceRequest margen_resload_request;
typedef WebCore::ResourceResponse margen_resload_response;
typedef WebCore::FormData margen_resload_form_data;
typedef WebCore::CachedResource margen_resload_resource;
typedef RecordingImageClient margen_resload_image_client;
typedef RecordingClient margen_resload_client;
#include <margen/resload.h>

// Every C function defined here is declared in margen/resload.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;

namespace {

String fromUTF8(const char* utf8, size_t length)
{
    if (!length)
        return emptyString();
    return String::fromUTF8(std::span { reinterpret_cast<const char8_t*>(utf8), length });
}

void* copyBytes(std::span<const uint8_t> bytes, size_t* length)
{
    auto* out = static_cast<uint8_t*>(std::malloc(bytes.size() + 1));
    RELEASE_ASSERT(out);
    if (!bytes.empty())
        std::memcpy(out, bytes.data(), bytes.size());
    out[bytes.size()] = 0;
    *length = bytes.size();
    return out;
}

char* copyOut(const String& string, size_t* length)
{
    auto utf8 = string.utf8();
    return static_cast<char*>(copyBytes(byteCast<uint8_t>(utf8.span()), length));
}

// Header maps cross as "name\0value\0name\0value\0...".
char* copyOutHeaders(const HTTPHeaderMap& headers, size_t* length)
{
    Vector<uint8_t> bytes;
    auto append = [&](const String& string) {
        auto utf8 = string.utf8();
        bytes.append(byteCast<uint8_t>(utf8.span()));
        bytes.append(0);
    };
    for (auto& header : headers) {
        append(header.key);
        append(header.value);
    }
    return static_cast<char*>(copyBytes(bytes.span(), length));
}

const char* algorithmName(ResourceCryptographicDigest::Algorithm algorithm)
{
    switch (algorithm) {
    case ResourceCryptographicDigest::Algorithm::SHA256:
        return "sha256";
    case ResourceCryptographicDigest::Algorithm::SHA384:
        return "sha384";
    case ResourceCryptographicDigest::Algorithm::SHA512:
        return "sha512";
    }
    return "";
}

// A client that keeps a cached resource live (referenced by a page, in the cache's terms) and records what the
// resource told it.
class RecordingClient final : public CachedRawResourceClient, public RefCounted<RecordingClient> {
public:
    static Ref<RecordingClient> create() { return adoptRef(*new RecordingClient); }

    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    void notifyFinished(CachedResource&, const NetworkLoadMetrics&, LoadWillContinueInAnotherProcess) final { ++m_finishedCount; }
    void dataReceived(CachedResource&, const SharedBuffer& buffer) final { m_bytesReceived += buffer.size(); }

    unsigned finishedCount() const { return m_finishedCount; }
    uint64_t bytesReceived() const { return m_bytesReceived; }

private:
    RecordingClient() = default;

    unsigned m_finishedCount { 0 };
    uint64_t m_bytesReceived { 0 };
};

// A client of a cached image (in the engine, an image element or a renderer), recording what the image told it.
class RecordingImageClient final : public CachedImageClient, public RefCounted<RecordingImageClient> {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(RecordingImageClient);
public:
    static Ref<RecordingImageClient> create() { return adoptRef(*new RecordingImageClient); }

    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    void imageChanged(CachedImage*, const IntRect*) final { ++m_imageChangedCount; }
    void notifyFinished(CachedResource&, const NetworkLoadMetrics&, LoadWillContinueInAnotherProcess) final { ++m_finishedCount; }

    unsigned imageChangedCount() const { return m_imageChangedCount; }
    unsigned finishedCount() const { return m_finishedCount; }

private:
    RecordingImageClient() = default;

    unsigned m_imageChangedCount { 0 };
    unsigned m_finishedCount { 0 };
};

} // namespace

extern "C" {

void margen_resload_string_free(char* string)
{
    std::free(string);
}

void margen_resload_bytes_free(uint8_t* bytes)
{
    std::free(bytes);
}

// Requests (ResourceRequest).

ResourceRequest* margen_resload_request_new(const char* url, size_t length)
{
    return new ResourceRequest(URL { fromUTF8(url, length) });
}

void margen_resload_request_free(ResourceRequest* request)
{
    delete request;
}

// `part`: 0 the URL, 1 the method, 2 the Referer header, 3 the Origin header, 4 the Content-Type header, 5 the
// User-Agent header, 6 the first party for cookies, 7 the cache partition.
char* margen_resload_request_get(const ResourceRequest* request, uint32_t part, size_t* length)
{
    String value;
    switch (part) {
    case 0:
        value = request->url().string();
        break;
    case 1:
        value = request->httpMethod();
        break;
    case 2:
        value = request->httpReferrer();
        break;
    case 3:
        value = request->httpOrigin();
        break;
    case 4:
        value = request->httpContentType();
        break;
    case 5:
        value = request->httpUserAgent();
        break;
    case 6:
        value = request->firstPartyForCookies().string();
        break;
    case 7:
        value = request->cachePartition();
        break;
    default:
        break;
    }
    return copyOut(value, length);
}

// `part` as for margen_resload_request_get(); 7 is read-only. An empty value clears the header.
void margen_resload_request_set(ResourceRequest* request, uint32_t part, const char* utf8, size_t length)
{
    auto value = fromUTF8(utf8, length);
    switch (part) {
    case 0:
        request->setURL(URL { value });
        break;
    case 1:
        request->setHTTPMethod(value);
        break;
    case 2:
        if (value.isEmpty())
            request->clearHTTPReferrer();
        else
            request->setHTTPReferrer(value);
        break;
    case 3:
        if (value.isEmpty())
            request->clearHTTPOrigin();
        else
            request->setHTTPOrigin(value);
        break;
    case 4:
        if (value.isEmpty())
            request->clearHTTPContentType();
        else
            request->setHTTPContentType(value);
        break;
    case 5:
        request->setHTTPUserAgent(value);
        break;
    case 6:
        request->setFirstPartyForCookies(URL { value });
        break;
    default:
        break;
    }
}

// The value of header `name` (any case); `present` tells an absent header from an empty one.
char* margen_resload_request_header(const ResourceRequest* request, const char* name, size_t nameLength, bool* present, size_t* length)
{
    auto headerName = fromUTF8(name, nameLength);
    *present = request->httpHeaderFields().contains(headerName);
    return copyOut(request->httpHeaderField(headerName), length);
}

// `mode`: 0 set (replacing any value), 1 add (appending ", value" to an existing one), 2 remove.
void margen_resload_request_change_header(ResourceRequest* request, uint32_t mode, const char* name, size_t nameLength, const char* value, size_t valueLength)
{
    auto headerName = fromUTF8(name, nameLength);
    switch (mode) {
    case 0:
        request->setHTTPHeaderField(headerName, fromUTF8(value, valueLength));
        break;
    case 1:
        request->addHTTPHeaderField(headerName, fromUTF8(value, valueLength));
        break;
    case 2:
        request->removeHTTPHeaderField(headerName);
        break;
    default:
        break;
    }
}

char* margen_resload_request_headers(const ResourceRequest* request, size_t* length)
{
    return copyOutHeaders(request->httpHeaderFields(), length);
}

uint8_t margen_resload_request_cache_policy(const ResourceRequest* request)
{
    return static_cast<uint8_t>(request->cachePolicy());
}

void margen_resload_request_set_cache_policy(ResourceRequest* request, uint8_t policy)
{
    if (policy <= static_cast<uint8_t>(ResourceRequestCachePolicy::RefreshAnyCacheData))
        request->setCachePolicy(static_cast<ResourceRequestCachePolicy>(policy));
}

// Whether the request carries a validator (If-Modified-Since, If-None-Match, If-Range, ...).
bool margen_resload_request_is_conditional(const ResourceRequest* request)
{
    return request->isConditional();
}

void margen_resload_request_make_unconditional(ResourceRequest* request)
{
    request->makeUnconditional();
}

bool margen_resload_request_equal(const ResourceRequest* a, const ResourceRequest* b)
{
    return ResourceRequestBase::equal(*a, *b);
}

// Sets the request body to the form data (shared, not copied), or clears it for null.
void margen_resload_request_set_body(ResourceRequest* request, FormData* body)
{
    request->setHTTPBody(RefPtr { body });
}

// The request body without file contents; `present` is false when the request has no body.
uint8_t* margen_resload_request_body(const ResourceRequest* request, bool* present, size_t* length)
{
    RefPtr body = request->httpBody();
    *present = !!body;
    return static_cast<uint8_t*>(copyBytes(body ? body->flatten().span() : std::span<const uint8_t> { }, length));
}

// The request a redirect `response` to `request` leads to (Fetch, "HTTP-redirect fetch"): the Location URL resolved
// against the response URL, a POST turned into a GET for 301/302 and a non-HEAD into a GET for 303.
ResourceRequest* margen_resload_request_redirected(const ResourceRequest* request, const ResourceResponse* response, bool clearReferrerOnHTTPSToHTTP)
{
    return new ResourceRequest(request->redirectedRequest(*response, clearReferrerOnHTTPSToHTTP));
}

// Responses (ResourceResponse).

ResourceResponse* margen_resload_response_new(const char* url, size_t urlLength, const char* mimeType, size_t mimeTypeLength, int64_t expectedLength, const char* encoding, size_t encodingLength)
{
    return new ResourceResponse(URL { fromUTF8(url, urlLength) }, fromUTF8(mimeType, mimeTypeLength), expectedLength, encodingLength ? fromUTF8(encoding, encodingLength) : String());
}

void margen_resload_response_free(ResourceResponse* response)
{
    delete response;
}

void margen_resload_response_set_status(ResourceResponse* response, int32_t code, const char* text, size_t textLength)
{
    response->setHTTPStatusCode(code);
    response->setHTTPStatusText(fromUTF8(text, textLength));
}

int32_t margen_resload_response_status(const ResourceResponse* response)
{
    return response->httpStatusCode();
}

// `part`: 0 the URL, 1 the MIME type, 2 the text encoding name, 3 the status text, 4 the suggested file name (from
// Content-Disposition), 5 the Content-Range header as the engine parsed and serializes it (empty when invalid).
char* margen_resload_response_get(const ResourceResponse* response, uint32_t part, size_t* length)
{
    String value;
    switch (part) {
    case 0:
        value = response->url().string();
        break;
    case 1:
        value = response->mimeType();
        break;
    case 2:
        value = response->textEncodingName();
        break;
    case 3:
        value = response->httpStatusText();
        break;
    case 4:
        value = response->suggestedFilename();
        break;
    case 5:
        value = response->contentRange().isValid() ? response->contentRange().headerValue() : emptyString();
        break;
    default:
        break;
    }
    return copyOut(value, length);
}

int64_t margen_resload_response_expected_content_length(const ResourceResponse* response)
{
    return response->expectedContentLength();
}

char* margen_resload_response_header(const ResourceResponse* response, const char* name, size_t nameLength, bool* present, size_t* length)
{
    auto headerName = fromUTF8(name, nameLength);
    *present = response->httpHeaderFields().contains(headerName);
    return copyOut(response->httpHeaderField(headerName), length);
}

// `mode`: 0 set, 1 add.
void margen_resload_response_change_header(ResourceResponse* response, uint32_t mode, const char* name, size_t nameLength, const char* value, size_t valueLength)
{
    auto headerName = fromUTF8(name, nameLength);
    if (mode)
        response->addHTTPHeaderField(headerName, fromUTF8(value, valueLength));
    else
        response->setHTTPHeaderField(headerName, fromUTF8(value, valueLength));
}

char* margen_resload_response_headers(const ResourceResponse* response, size_t* length)
{
    return copyOutHeaders(response->httpHeaderFields(), length);
}

// `flag`: 0 successful (2xx), 1 a redirection (301, 302, 303, 307, 308), 2 an attachment (Content-Disposition), and
// the Cache-Control directives 3 no-cache, 4 no-store, 5 public, 6 must-revalidate, 7 immutable.
bool margen_resload_response_flag(const ResourceResponse* response, uint32_t flag)
{
    switch (flag) {
    case 0:
        return response->isSuccessful();
    case 1:
        return response->isRedirection();
    case 2:
        return response->isAttachment();
    case 3:
        return response->cacheControlContainsNoCache();
    case 4:
        return response->cacheControlContainsNoStore();
    case 5:
        return response->cacheControlContainsPublic();
    case 6:
        return response->cacheControlContainsMustRevalidate();
    case 7:
        return response->cacheControlContainsImmutable();
    default:
        return false;
    }
}

// Cache-Control max-age in seconds; `present` is false without one.
double margen_resload_response_max_age(const ResourceResponse* response, bool* present)
{
    auto maxAge = response->cacheControlMaxAge();
    *present = !!maxAge;
    return maxAge ? maxAge->seconds() : 0;
}

// How long the response is fresh for, in seconds (RFC 9111 section 4.2.1, with the heuristic of section 4.2.2), given
// when it was received (seconds since the Unix epoch).
double margen_resload_response_freshness_lifetime(const ResourceResponse* response, double receivedAt)
{
    return computeFreshnessLifetimeForHTTPFamily(*response, WallTime::fromRawSeconds(receivedAt)).seconds();
}

// The request header values the response's Vary header names, as "name\0value\0..."; empty when the response is
// not reusable for another request (Vary: *).
char* margen_resload_varying_request_headers(const ResourceRequest* request, const ResourceResponse* response, bool* reusable, size_t* length)
{
    auto varying = collectVaryingRequestHeaders(nullptr, *request, *response);
    HTTPHeaderMap headers;
    for (auto& [name, value] : varying)
        headers.add(name, value);
    *reusable = !response->httpHeaderField(HTTPHeaderName::Vary).contains('*');
    return copyOutHeaders(headers, length);
}

// Whether `request` sends the same values for the headers `response` varies on as `original` did.
bool margen_resload_varying_request_headers_match(const ResourceRequest* original, const ResourceResponse* response, const ResourceRequest* request)
{
    return verifyVaryingRequestHeaders(nullptr, collectVaryingRequestHeaders(nullptr, *original, *response), *request);
}

char* margen_resload_sanitize_suggested_filename(const char* name, size_t nameLength, size_t* length)
{
    return copyOut(ResourceResponseBase::sanitizeSuggestedFilename(fromUTF8(name, nameLength)), length);
}

// Form data (FormData).

// Encodes a form data set. `kind`: 0 application/x-www-form-urlencoded, 1 text/plain, 2 multipart/form-data.
FormData* margen_resload_form_data_encode(const margen_resload_form_entry* entries, size_t count, const char* encoding, size_t encodingLength, uint32_t kind)
{
    Vector<FormDataEntry> formEntries;
    for (auto& entry : std::span { entries, count }) {
        if (entry.is_file)
            formEntries.append({ fromUTF8(entry.name, entry.name_len), FormDataFileEntry { fromUTF8(entry.value, entry.value_len), fromUTF8(entry.content_type, entry.content_type_len), fromUTF8(entry.path, entry.path_len), { } } });
        else
            formEntries.append({ fromUTF8(entry.name, entry.name_len), fromUTF8(entry.value, entry.value_len) });
    }
    PAL::TextEncoding textEncoding { fromUTF8(encoding, encodingLength) };
    if (!textEncoding.isValid())
        textEncoding = PAL::UTF8Encoding();
    Ref formData = kind == 2 ? FormData::createMultiPart(formEntries, textEncoding)
        : FormData::create(formEntries, textEncoding, kind == 1 ? FormData::EncodingType::TextPlain : FormData::EncodingType::FormURLEncoded);
    return &formData.leakRef();
}

FormData* margen_resload_form_data_from_bytes(const uint8_t* bytes, size_t length)
{
    return &FormData::create(std::span { bytes, length }).leakRef();
}

void margen_resload_form_data_release(FormData* formData)
{
    formData->deref();
}

// The encoded bytes, without the contents of files.
uint8_t* margen_resload_form_data_flatten(const FormData* formData, size_t* length)
{
    return static_cast<uint8_t*>(copyBytes(formData->flatten().span(), length));
}

// The multipart boundary; empty unless the data is multipart/form-data.
char* margen_resload_form_data_boundary(const FormData* formData, size_t* length)
{
    return static_cast<char*>(copyBytes(formData->boundary().span(), length));
}

// The length of the body as sent, file contents included.
uint64_t margen_resload_form_data_length(const FormData* formData)
{
    return formData->lengthInBytes();
}

// Integrity metadata (Subresource Integrity).

// Parses an integrity attribute into "algorithm\0base64 digest\0..." for the hash expressions the engine supports;
// `none` is true when the attribute holds no valid metadata (every resource then matches).
char* margen_resload_parse_integrity(const char* metadata, size_t metadataLength, bool* none, size_t* length)
{
    auto parsed = parseIntegrityMetadata(fromUTF8(metadata, metadataLength));
    *none = !parsed;
    Vector<uint8_t> bytes;
    if (parsed) {
        for (auto& digest : *parsed) {
            bytes.append(byteCast<uint8_t>(std::span { algorithmName(digest.algorithm), std::strlen(algorithmName(digest.algorithm)) }));
            bytes.append(0);
            auto value = digest.digest.utf8();
            bytes.append(byteCast<uint8_t>(value.span()));
            bytes.append(0);
        }
    }
    return static_cast<char*>(copyBytes(bytes.span(), length));
}

// The digest of `bytes` with an integrity hash function (0: SHA-256, 1: SHA-384, 2: SHA-512), as Subresource
// Integrity and Content Security Policy hash sources compute it.
uint8_t* margen_resload_digest(uint32_t algorithm, const uint8_t* bytes, size_t byteLength, size_t* length)
{
    static constexpr std::array algorithms { ResourceCryptographicDigest::Algorithm::SHA256, ResourceCryptographicDigest::Algorithm::SHA384, ResourceCryptographicDigest::Algorithm::SHA512 };
    RELEASE_ASSERT(algorithm < algorithms.size());
    auto digest = cryptographicDigestForBytes(algorithms[algorithm], std::span { bytes, byteLength });
    return static_cast<uint8_t*>(copyBytes(digest.value.span(), length));
}

// data: URLs (DataURLDecoder).

// Decodes a data: URL. Returns the body, or null when the URL is not a valid data: URL; `mediaType` gets
// "mime type\0charset\0content type\0".
uint8_t* margen_resload_decode_data_url(const char* url, size_t urlLength, char** mediaType, size_t* mediaTypeLength, size_t* length)
{
    auto result = DataURLDecoder::decode(URL { fromUTF8(url, urlLength) });
    if (!result) {
        *mediaType = nullptr;
        *mediaTypeLength = 0;
        *length = 0;
        return nullptr;
    }
    Vector<uint8_t> type;
    for (auto& string : { result->mimeType, result->charset, result->contentType }) {
        auto utf8 = string.utf8();
        type.append(byteCast<uint8_t>(utf8.span()));
        type.append(0);
    }
    *mediaType = static_cast<char*>(copyBytes(type.span(), mediaTypeLength));
    return static_cast<uint8_t*>(copyBytes(result->data.span(), length));
}

// Content-Range values (ParsedContentRange).

bool margen_resload_parse_content_range(const char* value, size_t valueLength, int64_t* first, int64_t* last, int64_t* instanceLength)
{
    ParsedContentRange range { fromUTF8(value, valueLength) };
    *first = range.firstBytePosition();
    *last = range.lastBytePosition();
    *instanceLength = range.instanceLength();
    return range.isValid();
}

// Cached resources and the memory cache (CachedRawResource, MemoryCache).

// A raw resource (a fetch() or XMLHttpRequest load, in the engine) for `request`, requested by a document of origin
// `documentOrigin`. The resource is pending until margen_resload_resource_finish().
CachedResource* margen_resload_resource_new(const ResourceRequest* request, const char* documentOrigin, size_t documentOriginLength)
{
    ResourceLoaderOptions options;
    options.mode = FetchOptions::Mode::Cors;
    CachedResourceRequest cachedRequest { ResourceRequest { *request }, options };
    cachedRequest.setOrigin(SecurityOrigin::createFromString(fromUTF8(documentOrigin, documentOriginLength)));
    Ref resource = adoptRef(*new CachedRawResource(WTF::move(cachedRequest), CachedResource::Type::RawResource, PAL::SessionID::defaultSessionID(), nullptr));
    // What CachedResource::load() does when a loader starts the load.
    resource->setLoading(true);
    return &resource.leakRef();
}

// An image resource (CachedImage) for `request`, requested by a document of origin `documentOrigin`, pending until
// margen_resload_resource_finish(). No image layer is installed in this crate, so the image's bytes never become a drawable
// image.
CachedResource* margen_resload_image_new(const ResourceRequest* request, const char* documentOrigin, size_t documentOriginLength)
{
    CachedResourceRequest cachedRequest { ResourceRequest { *request }, ResourceLoaderOptions { } };
    cachedRequest.setOrigin(SecurityOrigin::createFromString(fromUTF8(documentOrigin, documentOriginLength)));
    Ref image = adoptRef(*new CachedImage(WTF::move(cachedRequest), PAL::SessionID::defaultSessionID(), nullptr));
    // What CachedResource::load() does when a loader starts the load. An image starts with the Unknown status, which
    // means "not requested yet", until its loader exists.
    image->setLoading(true);
    image->setStatus(CachedResource::Pending);
    return &image.leakRef();
}

// The size of an image resource as an element without a renderer asks for it. `what`: 0 the used size at the zoom
// multiplier `factor` (CachedImage::imageSize), 1 the unclamped intrinsic size at the density `factor`
// (CachedImage::unclampedImageSize with multiplier 1). False for a resource that is not an image.
bool margen_resload_image_size(const CachedResource* resource, uint32_t what, float factor, float* width, float* height)
{
    auto* image = dynamicDowncast<CachedImage>(resource);
    if (!image)
        return false;
    auto size = what ? image->unclampedImageSize({ }, 1.0f, CachedImage::IntrinsicSize, factor) : image->imageSize({ }, factor);
    *width = size.width().toFloat();
    *height = size.height().toFloat();
    return true;
}

// `flag`: 0 the image has content (CachedImage::hasImage), 1 it has an image to draw (CachedImage::image() is not null),
// 2 it would draw the broken-image icon. False for a resource that is not an image.
bool margen_resload_image_flag(const CachedResource* resource, uint32_t flag)
{
    auto* image = dynamicDowncast<CachedImage>(resource);
    if (!image)
        return false;
    switch (flag) {
    case 0:
        return image->hasImage();
    case 1:
        return !!image->image();
    case 2:
        return image->willPaintBrokenImage();
    default:
        return false;
    }
}

RecordingImageClient* margen_resload_image_client_new()
{
    return &RecordingImageClient::create().leakRef();
}

void margen_resload_image_client_release(RecordingImageClient* client)
{
    client->deref();
}

// False, and nothing happens, when the resource is not an image.
bool margen_resload_image_client_attach(CachedResource* resource, RecordingImageClient* client, bool attach)
{
    if (!is<CachedImage>(*resource))
        return false;
    if (attach)
        resource->addClient(*client);
    else
        resource->removeClient(*client);
    return true;
}

// `what`: 0 how many times the image told the client it changed, 1 how many times it reported it finished loading.
uint64_t margen_resload_image_client_count(const RecordingImageClient* client, uint32_t what)
{
    return what ? client->finishedCount() : client->imageChangedCount();
}

void margen_resload_resource_release(CachedResource* resource)
{
    resource->deref();
}

// Delivers `response` and `body` to the resource as a load would, and finishes it. There is no loader (the loader is
// above this crate): CachedRawResource::responseReceived() reads the loader's identifier and then tells raw clients of
// the response, so the response goes through CachedResource's handling, which records it and its time.
void margen_resload_resource_finish(CachedResource* resource, const ResourceResponse* response, const uint8_t* body, size_t bodyLength)
{
    resource->CachedResource::responseReceived(ResourceResponse { *response });
    Ref buffer = SharedBuffer::create(std::span { body, bodyLength });
    resource->updateBuffer(buffer.get());
    resource->finishLoading(buffer.ptr(), { });
    resource->finish();
}

// `part`: 0 the URL, 1 the response MIME type, 2 the response status text.
char* margen_resload_resource_get(const CachedResource* resource, uint32_t part, size_t* length)
{
    String value;
    switch (part) {
    case 0:
        value = resource->url().string();
        break;
    case 1:
        value = resource->response().mimeType();
        break;
    case 2:
        value = resource->response().httpStatusText();
        break;
    default:
        break;
    }
    return copyOut(value, length);
}

// The body the resource holds; `present` is false when it holds none.
uint8_t* margen_resload_resource_body(const CachedResource* resource, bool* present, size_t* length)
{
    RefPtr data = resource->resourceBuffer();
    *present = !!data;
    if (!data)
        return static_cast<uint8_t*>(copyBytes({ }, length));
    return static_cast<uint8_t*>(copyBytes(data->makeContiguous()->span(), length));
}

// `what`: 0 the encoded size (its body), 1 the size the cache counts for it, 2 the number of clients.
uint64_t margen_resload_resource_size(const CachedResource* resource, uint32_t what)
{
    switch (what) {
    case 0:
        return resource->encodedSize();
    case 1:
        return resource->size();
    case 2:
        return resource->numberOfClients();
    default:
        return 0;
    }
}

// `flag`: 0 in the memory cache, 1 loaded, 2 an error occurred, 3 a CORS-same-origin load, 4 cross-origin, 5 expired.
bool margen_resload_resource_flag(const CachedResource* resource, uint32_t flag)
{
    switch (flag) {
    case 0:
        return resource->inCache();
    case 1:
        return resource->isLoaded();
    case 2:
        return resource->errorOccurred();
    case 3:
        return resource->isCORSSameOrigin();
    case 4:
        return resource->isCrossOrigin();
    case 5:
        return resource->isExpired();
    default:
        return false;
    }
}

// Whether the resource's body matches an integrity attribute (Subresource Integrity, "does response match
// metadataList").
bool margen_resload_resource_matches_integrity(const CachedResource* resource, const char* metadata, size_t metadataLength)
{
    return matchIntegrityMetadata(*resource, fromUTF8(metadata, metadataLength));
}

// Clients: while a resource has one it is live (a page uses it) and the cache does not evict it.
RecordingClient* margen_resload_client_new()
{
    return &RecordingClient::create().leakRef();
}

void margen_resload_client_release(RecordingClient* client)
{
    client->deref();
}

void margen_resload_client_attach(CachedResource* resource, RecordingClient* client, bool attach)
{
    if (attach)
        resource->addClient(*client);
    else
        resource->removeClient(*client);
}

// `what`: 0 how many times the resource reported it finished, 1 how many body bytes it delivered.
uint64_t margen_resload_client_count(const RecordingClient* client, uint32_t what)
{
    return what ? client->bytesReceived() : client->finishedCount();
}

bool margen_resload_cache_add(CachedResource* resource)
{
    return MemoryCache::singleton().add(*resource);
}

void margen_resload_cache_remove(CachedResource* resource)
{
    MemoryCache::singleton().remove(*resource);
}

// The resource the cache holds for `request` (its URL without fragment, and its cache partition); null for none. The
// pointer identifies the resource and is not a reference.
const CachedResource* margen_resload_cache_lookup(const ResourceRequest* request)
{
    return MemoryCache::singleton().resourceForRequest(*request, PAL::SessionID::defaultSessionID());
}

// The bytes the cache counts: live (used by a page) plus dead.
uint64_t margen_resload_cache_size()
{
    return MemoryCache::singleton().size();
}

void margen_resload_cache_set_capacities(uint32_t minDeadBytes, uint32_t maxDeadBytes, uint32_t totalBytes)
{
    MemoryCache::singleton().setCapacities(minDeadBytes, maxDeadBytes, totalBytes);
}

// `what`: 0 prune dead resources down to the dead capacity, 1 prune dead resources down to `bytes`, 2 evict every
// resource.
void margen_resload_cache_prune(uint32_t what, uint32_t bytes)
{
    switch (what) {
    case 0:
        MemoryCache::singleton().pruneDeadResources();
        break;
    case 1:
        MemoryCache::singleton().pruneDeadResourcesToSize(bytes);
        break;
    case 2:
        MemoryCache::singleton().evictResources();
        break;
    default:
        break;
    }
}

} // extern "C"
