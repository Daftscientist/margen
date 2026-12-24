// SPDX-License-Identifier: LGPL-2.0-or-later AND BSD-2-Clause
// Copyright (c) 2026 Margen contributors
// Adapted from WebKit's loader/cache/CachedResourceLoader.cpp (LGPL-2.0-or-later; Copyright (C) 1998 Lars Knoll,
// (C) 2001 Dirk Mueller, (C) 2002 Waldo Bastian, (C) 2004-2025 Apple Inc., (C) 2009 Torch Mobile Inc.) and
// loader/SubresourceLoader.cpp (BSD-2-Clause; Copyright (C) 2006-2026 Apple Inc.), whose request, CSP, CORS, redirect
// and response steps it follows for loads that the host's hook answers.
//
// The requester of HostResourceRequester.h. The order of the checks follows WebKit's CachedResourceLoader::requestResource
// and SubresourceLoader (didReceiveResponse, willSendRequestInternal, didFinishLoading, didFail).
#include "config.h"
#include "HostResourceRequester.h"

#include "CachedCSSStyleSheet.h"
#include "CachedFont.h"
#include "CachedImage.h"
#include "CachedResource.h"
#include "CachedResourceHandle.h"
#include "CachedResourceRequest.h"
#include "CachedSVGDocument.h"
#include "CachePolicy.h"
#include "ContentSecurityPolicy.h"
#include "CrossOriginAccessControl.h"
#include "DataURLDecoder.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "HTTPHeaderMap.h"
#include "HTTPParsers.h"
#include "KeepaliveRequestTracker.h"
#include "OriginAccessPatterns.h"
#include "ResourceError.h"
#include "ResourceLoadHandle.h"
#include "ResourceResponse.h"
#include "SecurityOrigin.h"
#include "SecurityOriginPolicy.h"
#include "Settings.h"
#include "SharedBuffer.h"
#include <pal/SessionID.h>
#include <wtf/text/MakeString.h>

namespace Margen {

using namespace WebCore;

namespace {

String fromUTF8(const char* text, size_t length) { return String::fromUTF8(std::span { text, length }); }

margen_str str(const CString& text) { return margen_str { text.data(), text.length() }; }

// Reads text through one of margen/loader.h's copy functions.
template<typename Copy> String readText(Copy&& copy)
{
    size_t length = copy(nullptr, 0);
    if (length == MARGEN_LOAD_ABSENT)
        return { };
    Vector<char> buffer(length);
    copy(buffer.mutableSpan().data(), length);
    return fromUTF8(buffer.span().data(), length);
}

margen_load_kind kindOf(CachedResourceType type)
{
    switch (type) {
    case CachedResourceType::CSSStyleSheet:
        return MARGEN_LOAD_KIND_STYLE;
    case CachedResourceType::FontResource:
    case CachedResourceType::SVGFontResource:
        return MARGEN_LOAD_KIND_FONT;
    case CachedResourceType::ImageResource:
        return MARGEN_LOAD_KIND_IMAGE;
    case CachedResourceType::SVGDocumentResource:
        return MARGEN_LOAD_KIND_SVG_DOCUMENT;
    default:
        return MARGEN_LOAD_KIND_OTHER;
    }
}

margen_load_mode modeOf(FetchOptions::Mode mode)
{
    switch (mode) {
    case FetchOptions::Mode::Cors:
        return MARGEN_LOAD_MODE_CORS;
    case FetchOptions::Mode::SameOrigin:
        return MARGEN_LOAD_MODE_SAME_ORIGIN;
    default:
        return MARGEN_LOAD_MODE_NO_CORS;
    }
}

bool isRedirect(int status)
{
    return status == 301 || status == 302 || status == 303 || status == 307 || status == 308;
}

ResourceError loadError(const URL& url, const String& message, ResourceError::Type type = ResourceError::Type::General)
{
    return ResourceError { "Margen"_s, 0, url, message, type };
}

} // namespace

// One load of one resource through the hook: the resource's ResourceLoadHandle while it loads.
class HostLoad final : public RefCounted<HostLoad>, public ResourceLoadHandle {
public:
    static Ref<HostLoad> create(HostResourceRequester& requester, CachedResource& resource, ResourceRequest&& request, const ResourceLoaderOptions& options)
    {
        return adoptRef(*new HostLoad(requester, resource, WTF::move(request), options));
    }

    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    std::optional<ResourceLoaderIdentifier> loadIdentifier() const final { return std::nullopt; }
    void cancelLoad() final { cancel(); }
    void cancelLoadIfNotFinishing() final { cancel(); }
    bool loadReachedTerminalState() const final { return m_ended; }
    void setLoadDataBufferingPolicy(DataBufferingPolicy) final { }
    void setLoadDefersLoading(bool) final { }
    void clearLoadedData() final { }
#if USE(QUICK_LOOK)
    bool loadIsQuickLookResource() const final { return false; }
#endif
    std::optional<bool> shouldPaintBrokenImageForLoad(const URL&) const final { return std::nullopt; }
    // SubresourceLoader answers with the frame's setting; a document without a frame has its own settings.
    std::optional<DownloadableBinaryFontTrustedTypes> downloadableBinaryFontTrustedTypesForLoad() const final
    {
        if (RefPtr document = m_requester->document())
            return document->settings().downloadableBinaryFontTrustedTypes();
        return std::nullopt;
    }
    bool loadIsDetachedOrStopping() const final { return m_ended; }

    CachedResource& resource() { return *m_resource; }
    const URL& url() const { return m_request.url(); }

    // The request as the hook sees it.
    margen_load_request* makeRequest() const;
    // Called once with the hook's answer (or a cancellation), on the document thread.
    void answered(const margen_load_outcome*);
    // Ends the load with `error`, as SubresourceLoader::didFail does.
    void fail(const ResourceError&);
    // Decodes a data: URL and ends the load with it.
    void loadDataURL();

    uint64_t m_hostRequest { 0 };
    bool m_waiting { false };

private:
    HostLoad(HostResourceRequester& requester, CachedResource& resource, ResourceRequest&& request, const ResourceLoaderOptions& options)
        : m_requester(requester)
        , m_resource(resource)
        , m_request(WTF::move(request))
        , m_options(options)
    {
        if (RefPtr origin = resource.origin())
            m_origin = &origin->securityOrigin();
    }

    void cancel();
    bool followRedirect(const ResourceResponse&);
    void deliver(ResourceResponse&&, Ref<SharedBuffer>&&);
    void end();
    bool isCrossOrigin() const { return m_resource->isCrossOrigin(); }
    bool checksCors() const { return m_requester->m_policy.cors && m_options.mode == FetchOptions::Mode::Cors; }
    StoredCredentialsPolicy credentialsPolicy() const
    {
        return m_options.credentials == FetchOptions::Credentials::Include ? StoredCredentialsPolicy::Use : StoredCredentialsPolicy::DoNotUse;
    }

    Ref<HostResourceRequester> m_requester;
    CachedResourceHandle<CachedResource> m_resource;
    ResourceRequest m_request;
    ResourceLoaderOptions m_options;
    // The origin the request is made from: the document's, or an opaque one after a redirect taints it (Fetch, "HTTP-redirect
    // fetch", step 14).
    RefPtr<const SecurityOrigin> m_origin;
    unsigned m_redirects { 0 };
    bool m_ended { false };
    bool m_cancelled { false };
};

margen_load_request* HostLoad::makeRequest() const
{
    auto url = m_request.url().string().utf8();
    auto* request = margen_load_request_new(str(url), kindOf(m_resource->type()));
    margen_load_request_set_redirects(request, m_redirects);
    margen_load_request_set_mode(request, m_requester->m_policy.cors ? modeOf(m_options.mode) : MARGEN_LOAD_MODE_NO_CORS);
    for (auto& header : m_request.httpHeaderFields()) {
        auto name = header.key.utf8();
        auto value = header.value.utf8();
        margen_load_request_set_header(request, str(name), str(value));
    }
    // A cross-origin CORS request carries its origin (Fetch, "append a request Origin header").
    if (checksCors() && isCrossOrigin() && m_origin) {
        auto origin = m_origin->toString().utf8();
        margen_load_request_set_origin(request, str(origin));
        margen_load_request_set_header(request, margen_str_from_cstr("Origin"), str(origin));
    }
    return request;
}

void HostLoad::cancel()
{
    if (m_ended)
        return;
    m_cancelled = true;
    if (m_waiting && m_requester->m_loader)
        margen_loader_cancel(m_requester->m_loader, m_hostRequest);
}

void HostLoad::end()
{
    if (m_ended)
        return;
    m_ended = true;
    m_requester->finished(*this);
}

void HostLoad::fail(const ResourceError& error)
{
    Ref protectedThis { *this };
    if (!m_cancelled) {
        Ref resource = *m_resource;
        resource->setResourceError(error);
        resource->error(CachedResource::LoadError);
    }
    end();
}

void HostLoad::loadDataURL()
{
    auto result = DataURLDecoder::decode(m_request.url());
    if (!result) {
        fail(loadError(m_request.url(), "the data: URL is not valid"_s));
        return;
    }
    ResourceResponse response { URL { m_request.url() }, String { result->mimeType }, static_cast<long long>(result->data.size()), String { result->charset } };
    response.setHTTPStatusCode(200);
    response.setHTTPStatusText("OK"_s);
    if (!result->contentType.isEmpty())
        response.setHTTPHeaderField(HTTPHeaderName::ContentType, result->contentType);
    deliver(WTF::move(response), SharedBuffer::create(WTF::move(result->data)));
}

void HostLoad::answered(const margen_load_outcome* outcome)
{
    Ref protectedThis { *this };
    m_waiting = false;
    if (m_cancelled) {
        end();
        return;
    }
    if (!margen_load_outcome_ok(outcome)) {
        auto message = readText([&](char* destination, size_t capacity) { return margen_load_outcome_error_message(outcome, destination, capacity); });
        auto kind = margen_load_outcome_error_kind(outcome);
        // A hook that drops a request without answering has failed it, and the element gets its error event. Only a load
        // that this side ends, because the document or its owner goes, is a cancellation, which fires none.
        auto type = kind == MARGEN_LOAD_ERROR_CANCELLED && m_requester->m_isClosed ? ResourceError::Type::Cancellation : kind == MARGEN_LOAD_ERROR_TIMEOUT ? ResourceError::Type::Timeout : ResourceError::Type::General;
        fail(loadError(m_request.url(), message, type));
        return;
    }

    const margen_load_response* answer = margen_load_outcome_response(outcome);
    // A hook that follows redirects itself reports the URL it ended at.
    URL url { m_request.url() };
    auto reportedURL = readText([&](char* destination, size_t capacity) { return margen_load_response_url(answer, destination, capacity); });
    if (!reportedURL.isEmpty())
        url = URL { reportedURL };
    auto contentType = readText([&](char* destination, size_t capacity) { return margen_load_response_header(answer, margen_str_from_cstr("Content-Type"), destination, capacity); });
    Vector<uint8_t> body(margen_load_response_body(answer, nullptr, 0));
    margen_load_response_body(answer, body.mutableSpan().data(), body.size());
    auto status = margen_load_response_status(answer);

    ResourceResponse response { URL { url }, extractMIMETypeFromMediaType(contentType), static_cast<long long>(body.size()), extractCharsetFromMediaType(contentType).toString() };
    response.setHTTPStatusCode(status);
    response.setHTTPStatusText(readText([&](char* destination, size_t capacity) { return margen_load_response_status_text(answer, destination, capacity); }));
    // Header names and values are read one by one: the response is copied out of the outcome.
    size_t headerCount = margen_load_response_header_count(answer);
    for (size_t i = 0; i < headerCount; ++i) {
        auto name = readText([&](char* destination, size_t capacity) { return margen_load_response_header_name(answer, i, destination, capacity); });
        auto value = readText([&](char* destination, size_t capacity) { return margen_load_response_header_value(answer, i, destination, capacity); });
        response.addHTTPHeaderField(name, value);
    }

    if (isRedirect(status) && response.httpHeaderFields().contains(HTTPHeaderName::Location)) {
        followRedirect(response);
        return;
    }
    deliver(WTF::move(response), SharedBuffer::create(WTF::move(body)));
}

// SubresourceLoader::willSendRequestInternal and checkRedirectionCrossOriginAccessControl, for a redirect the hook answered with.
bool HostLoad::followRedirect(const ResourceResponse& redirectResponse)
{
    URL previousURL = m_request.url();
    URL nextURL { previousURL, redirectResponse.httpHeaderField(HTTPHeaderName::Location) };
    if (!nextURL.isValid()) {
        fail(loadError(previousURL, "the redirect's Location is not a valid URL"_s));
        return false;
    }
    if (++m_redirects > 20) {
        fail(loadError(previousURL, makeString("more than 20 redirects in a row while loading "_s, m_resource->url().string())));
        return false;
    }

    bool wasCrossOrigin = isCrossOrigin();
    // A redirect response to a cross-origin CORS request is checked like any other response.
    if (checksCors() && wasCrossOrigin && m_origin) {
        auto check = passesAccessControlCheck(redirectResponse, credentialsPolicy(), *m_origin, &CrossOriginAccessControlCheckDisabler::singleton());
        if (!check) {
            fail(loadError(previousURL, check.error(), ResourceError::Type::AccessControl));
            return false;
        }
    }
    if (m_options.mode == FetchOptions::Mode::SameOrigin && m_origin && !m_origin->canRequest(nextURL, OriginAccessPatternsForWebProcess::singleton())) {
        fail(loadError(nextURL, "a same-origin request was redirected to another origin"_s, ResourceError::Type::AccessControl));
        return false;
    }
    if (checksCors()) {
        auto error = validateCrossOriginRedirectionURL(nextURL);
        if (!error.isNull()) {
            fail(loadError(nextURL, error, ResourceError::Type::AccessControl));
            return false;
        }
    }
    if (!m_requester->allowedByContentSecurityPolicy(m_resource->type(), nextURL, m_options, true, previousURL)) {
        fail(loadError(nextURL, makeString("the Content-Security-Policy of the document refuses "_s, nextURL.string()), ResourceError::Type::AccessControl));
        return false;
    }

    // The response is now cross-origin if the new URL is; a CORS request that goes cross-origin after already being
    // cross-origin is made from an opaque origin from then on.
    if (m_origin && m_options.mode != FetchOptions::Mode::SameOrigin && !m_origin->canRequest(nextURL, OriginAccessPatternsForWebProcess::singleton())) {
        if (checksCors() && wasCrossOrigin && !SecurityOrigin::create(previousURL)->isSameOriginAs(SecurityOrigin::create(nextURL)))
            m_origin = SecurityOrigin::createOpaque();
        m_resource->setCrossOrigin();
    }

    // 303, and 301 or 302 after a POST, continue as GET (Fetch, "HTTP-redirect fetch", step 12). Every request of a
    // subresource is a GET, so the method stays. The resource records the redirect as SubresourceLoader makes it do.
    ResourceRequest nextRequest { m_request };
    nextRequest.setURL(WTF::move(nextURL));
    m_resource->redirectReceived(WTF::move(nextRequest), redirectResponse, [this](ResourceRequest&& request) {
        m_request = WTF::move(request);
    });
    if (m_request.url().protocolIsData()) {
        loadDataURL();
        return true;
    }
    m_requester->startHostRequest(*this);
    return true;
}

// SubresourceLoader::didReceiveResponse and didFinishLoading.
void HostLoad::deliver(ResourceResponse&& response, Ref<SharedBuffer>&& body)
{
    Ref resource = *m_resource;
    if (checksCors() && isCrossOrigin() && m_origin && !m_request.url().protocolIsData()) {
        auto check = passesAccessControlCheck(response, credentialsPolicy(), *m_origin, &CrossOriginAccessControlCheckDisabler::singleton());
        if (!check) {
            fail(loadError(response.url(), check.error(), ResourceError::Type::AccessControl));
            return;
        }
    }
    response.setTainting(resource->responseTainting());
    response.setRedirected(m_redirects > 0);
    int status = response.httpStatusCode();
    resource->responseReceived(WTF::move(response));
    if (status >= 400 && !resource->shouldIgnoreHTTPStatusCodeErrors()) {
        resource->setResourceError(loadError(m_request.url(), makeString("the hook answered with status "_s, status)));
        resource->error(CachedResource::LoadError);
        end();
        return;
    }
    resource->updateBuffer(body.get());
    resource->finishLoading(body.ptr(), { });
    resource->finish();
    end();
}

static void hostAnswered(void* context, const margen_load_outcome* outcome)
{
    // The reference taken in startHostRequest.
    Ref load = adoptRef(*static_cast<HostLoad*>(context));
    load->answered(outcome);
}

Ref<HostResourceRequester> HostResourceRequester::create(Document& document, margen_loader* loader, Policy policy)
{
    return adoptRef(*new HostResourceRequester(document, loader, policy));
}

HostResourceRequester::HostResourceRequester(Document& document, margen_loader* loader, Policy policy)
    : m_document(document)
    , m_loader(loader)
    , m_policy(policy)
{
}

HostResourceRequester::~HostResourceRequester()
{
    // Each request still waiting ends as cancelled; its HostLoad sees that it was released with the requester.
    if (m_loader)
        margen_loader_release(std::exchange(m_loader, nullptr));
}

void HostResourceRequester::close()
{
    Ref protectedThis { *this };
    m_isClosed = true;
    if (m_loader)
        margen_loader_release(std::exchange(m_loader, nullptr));
}

void HostResourceRequester::giveDocumentTheOriginOfItsURL(Document& document)
{
    const URL& url = document.url();
    if (!url.isValid() || url.isAboutBlank())
        return;
    document.setSecurityOriginPolicy(SecurityOriginPolicy::create(SecurityOrigin::create(url)));
}

size_t HostResourceRequester::poll()
{
    if (!m_loader)
        return 0;
    Ref protectedThis { *this };
    return margen_loader_poll(m_loader);
}

Document* HostResourceRequester::document() const
{
    return m_document.get();
}

void HostResourceRequester::setDocument(Document* document)
{
    m_document = document;
}

void HostResourceRequester::incrementRequestCount(const CachedResource& resource)
{
    if (!resource.ignoreForRequestCount())
        ++m_requestCount;
}

void HostResourceRequester::decrementRequestCount(const CachedResource& resource)
{
    if (!resource.ignoreForRequestCount())
        requestEnded();
}

void HostResourceRequester::requestEnded()
{
    ++m_endedCount;
    ASSERT(m_requestCount);
    if (m_requestCount && !--m_requestCount && m_whenIdle)
        m_whenIdle();
}

// CachedResourceLoader::allowedByContentSecurityPolicy.
bool HostResourceRequester::allowedByContentSecurityPolicy(CachedResourceType type, const URL& url, const ResourceLoaderOptions& options, bool afterRedirect, const URL& preRedirectURL) const
{
    if (!m_policy.csp || options.contentSecurityPolicyImposition == ContentSecurityPolicyImposition::SkipPolicyCheck)
        return true;
    RefPtr document = m_document.get();
    if (!document)
        return true;
    CheckedPtr policy = document->contentSecurityPolicy();
    if (!policy)
        return true;
    auto redirect = afterRedirect ? ContentSecurityPolicy::RedirectResponseReceived::Yes : ContentSecurityPolicy::RedirectResponseReceived::No;
    switch (type) {
    case CachedResourceType::CSSStyleSheet:
        return policy->allowStyleFromSource(url, std::nullopt, redirect, preRedirectURL, options.nonce);
    case CachedResourceType::FontResource:
    case CachedResourceType::SVGFontResource:
        return policy->allowFontFromSource(url, std::nullopt, redirect, preRedirectURL);
    case CachedResourceType::ImageResource:
        return policy->allowImageFromSource(url, std::nullopt, redirect, preRedirectURL);
    case CachedResourceType::SVGDocumentResource:
        return policy->allowImageFromSource(url, std::nullopt, redirect, preRedirectURL);
    default:
        return policy->allowObjectFromSource(url, std::nullopt, redirect, preRedirectURL);
    }
}

std::optional<ResourceError> HostResourceRequester::checkRequest(CachedResourceType type, CachedResourceRequest& request)
{
    RefPtr document = m_document.get();
    if (!document)
        return loadError(request.resourceRequest().url(), "the document is gone"_s, ResourceError::Type::Cancellation);
    const URL& url = request.resourceRequest().url();
    if (!url.isValid())
        return loadError(url, "the URL is not valid"_s);
    if (!request.origin())
        request.setOrigin(document->securityOrigin());
    // Fonts are fetched in CORS mode with same-origin credentials (CSS Fonts 4, "font fetching requirements").
    if (m_policy.cors && (type == CachedResourceType::FontResource || type == CachedResourceType::SVGFontResource) && !url.protocolIsData()) {
        auto options = request.options();
        if (options.mode == FetchOptions::Mode::NoCors) {
            options.mode = FetchOptions::Mode::Cors;
            options.credentials = FetchOptions::Credentials::SameOrigin;
            request.setOptions(WTF::move(options));
        }
    }
    if (request.options().mode == FetchOptions::Mode::SameOrigin && !url.protocolIsData() && !document->securityOrigin().canRequest(url, OriginAccessPatternsForWebProcess::singleton()))
        return loadError(url, makeString("a same-origin request for "_s, url.string(), " goes to another origin"_s), ResourceError::Type::AccessControl);
    if (!allowedByContentSecurityPolicy(type, url, request.options(), false, { }))
        return loadError(url, makeString("the Content-Security-Policy of the document refuses "_s, url.string()), ResourceError::Type::AccessControl);
    return std::nullopt;
}

// Two requests of one document may share a resource when they agree on everything that can change the answer or how it is
// read (CachedResourceLoader::determineRevalidationPolicy compares the same things).
static String reuseKey(CachedResourceType type, const CachedResourceRequest& request)
{
    return makeString(static_cast<unsigned>(type), ' ', static_cast<unsigned>(request.options().mode), ' ', static_cast<unsigned>(request.options().credentials), ' ', request.charset(), ' ', request.resourceRequest().url().string());
}

ResourceErrorOr<Ref<CachedResource>> HostResourceRequester::requestResource(CachedResourceType type, CachedResourceRequest&& request)
{
    if (auto error = checkRequest(type, request))
        return makeUnexpected(WTF::move(*error));
    auto key = reuseKey(type, request);
    if (RefPtr known = m_resources.get(key); known && !known->loadFailedOrCanceled())
        return known.releaseNonNull();
    request.setAcceptHeaderIfNone(type);
    auto session = PAL::SessionID::defaultSessionID();
    RefPtr<CachedResource> resource;
    switch (type) {
    case CachedResourceType::CSSStyleSheet:
        resource = adoptRef(*new CachedCSSStyleSheet(WTF::move(request), session, nullptr));
        break;
    case CachedResourceType::FontResource:
    case CachedResourceType::SVGFontResource:
        resource = adoptRef(*new CachedFont(WTF::move(request), session, nullptr, type));
        break;
    case CachedResourceType::ImageResource:
        resource = adoptRef(*new CachedImage(WTF::move(request), session, nullptr));
        break;
    default:
        return makeUnexpected(loadError(request.resourceRequest().url(), "this kind of resource is not loaded by Margen"_s));
    }
    m_resources.removeIf([](auto& entry) { return !entry.value; });
    m_resources.set(key, *resource);
    // A font is only marked as waiting here: it starts when text uses it (beginLoadFont). Everything else starts now.
    resource->load(*this);
    return resource.releaseNonNull();
}

ResourceErrorOr<RefPtr<CachedImage>> HostResourceRequester::requestImage(CachedResourceRequest&& request, ImageLoading)
{
    auto result = requestResource(CachedResourceType::ImageResource, WTF::move(request));
    if (!result)
        return makeUnexpected(WTF::move(result.error()));
    return RefPtr { downcast<CachedImage>(result.value().ptr()) };
}

ResourceErrorOr<Ref<CachedCSSStyleSheet>> HostResourceRequester::requestCSSStyleSheet(CachedResourceRequest&& request)
{
    auto result = requestResource(CachedResourceType::CSSStyleSheet, WTF::move(request));
    if (!result)
        return makeUnexpected(WTF::move(result.error()));
    return downcast<CachedCSSStyleSheet>(WTF::move(result.value()));
}

CachedResourceHandle<CachedCSSStyleSheet> HostResourceRequester::requestUserCSSStyleSheet(CachedResourceRequest&& request)
{
    auto result = requestCSSStyleSheet(WTF::move(request));
    if (!result)
        return { };
    return CachedResourceHandle<CachedCSSStyleSheet> { result.value().ptr() };
}

ResourceErrorOr<Ref<CachedFont>> HostResourceRequester::requestFont(CachedResourceRequest&& request, bool isSVG)
{
    auto result = requestResource(isSVG ? CachedResourceType::SVGFontResource : CachedResourceType::FontResource, WTF::move(request));
    if (!result)
        return makeUnexpected(WTF::move(result.error()));
    return downcast<CachedFont>(WTF::move(result.value()));
}

ResourceErrorOr<Ref<CachedSVGDocument>> HostResourceRequester::requestSVGDocument(CachedResourceRequest&& request)
{
    // docs/STUBS.md: SVG documents by URL (<use href=other.svg#id>, SVG images as documents) are not loaded yet.
    return makeUnexpected(loadError(request.resourceRequest().url(), "SVG documents referenced by URL are not loaded by Margen yet"_s));
}

#if ENABLE(XSLT)
ResourceErrorOr<Ref<CachedXSLStyleSheet>> HostResourceRequester::requestXSLStyleSheet(CachedResourceRequest&& request)
{
    return makeUnexpected(loadError(request.resourceRequest().url(), "XSLT style sheets are not loaded by Margen"_s));
}
#endif

ResourceErrorOr<Ref<CachedResource>> HostResourceRequester::requestLinkResource(CachedResourceType type, CachedResourceRequest&& request)
{
    return requestResource(type, WTF::move(request));
}

ResourceErrorOr<Ref<CachedResource>> HostResourceRequester::preload(CachedResourceType type, CachedResourceRequest&& request)
{
    return requestResource(type, WTF::move(request));
}

RefPtr<CachedImage> HostResourceRequester::createManuallyLoadedImage(CachedResourceRequest&& request, Document& document)
{
    if (!request.origin())
        request.setOrigin(document.securityOrigin());
    Ref image = adoptRef(*new CachedImage(WTF::move(request), PAL::SessionID::defaultSessionID(), nullptr));
    image->setStatus(CachedResource::Pending);
    image->setLoading(true);
    return image;
}

void HostResourceRequester::beginLoadFont(CachedFont& font)
{
    font.beginLoadIfNeeded(*this);
}

bool HostResourceRequester::mayStartLoad(const CachedResource&, bool, bool)
{
    return !!m_document;
}

CachePolicy HostResourceRequester::cachePolicy(CachedResourceType, const URL&) const
{
    return CachePolicy::Verify;
}

KeepaliveRequestTracker& HostResourceRequester::keepaliveRequestTracker()
{
    if (!m_keepaliveRequestTracker)
        m_keepaliveRequestTracker = KeepaliveRequestTracker::create();
    return *m_keepaliveRequestTracker;
}

void HostResourceRequester::startPingLoad(ResourceRequest& request, const HTTPHeaderMap&, const ResourceLoaderOptions&, ContentSecurityPolicyImposition, Function<void(const ResourceError&, const ResourceResponse&)>&& completion)
{
    completion(loadError(request.url(), "pings are not sent by Margen"_s), { });
}

void HostResourceRequester::startResourceLoad(CachedResource& resource, ResourceRequest&& request, const ResourceLoaderOptions& options, CompletionHandler<void(RefPtr<ResourceLoadHandle>&&)>&& completion)
{
    Ref load = HostLoad::create(*this, resource, WTF::move(request), options);
    incrementRequestCount(resource);
    completion(load.copyRef());
    if (load->url().protocolIsData()) {
        load->loadDataURL();
        return;
    }
    startHostRequest(load);
}

void HostResourceRequester::startHostRequest(HostLoad& load)
{
    if (m_isClosed) {
        load.fail(loadError(load.url(), makeString("the window that loaded for this document is gone; "_s, load.url().string(), " is not loaded"_s), ResourceError::Type::Cancellation));
        return;
    }
    if (!m_loader) {
        load.fail(loadError(load.url(), makeString("nothing is loaded without a load hook: give the window a Load engine with a hook to load "_s, load.url().string()), ResourceError::Type::AccessControl));
        return;
    }
    margen_load_request* request = load.makeRequest();
    load.m_waiting = true;
    // The reference hostAnswered adopts; the loader calls it exactly once.
    load.ref();
    load.m_hostRequest = margen_loader_start(m_loader, request, hostAnswered, &load);
    margen_load_request_free(request);
}

void HostResourceRequester::finished(HostLoad& load)
{
    Ref resource = load.resource();
    if (resource->loader() == &load)
        resource->clearLoader();
    decrementRequestCount(resource);
}

} // namespace Margen
