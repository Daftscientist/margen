// SPDX-License-Identifier: LGPL-2.0-or-later AND BSD-2-Clause
// Copyright (c) 2026 Margen contributors
// Adapted from WebKit's loader/cache/CachedResourceLoader.cpp (LGPL-2.0-or-later; Copyright (C) 1998 Lars Knoll,
// (C) 2001 Dirk Mueller, (C) 2002 Waldo Bastian, (C) 2004-2025 Apple Inc., (C) 2009 Torch Mobile Inc.) and
// loader/SubresourceLoader.cpp (BSD-2-Clause; Copyright (C) 2006-2026 Apple Inc.), whose request, CSP, CORS, redirect
// and response steps it follows for loads that the host's hook answers.
//
// The engine side of the Load engine: a document's ResourceRequester that gets every subresource from the host's load
// hook (margen/loader.h) instead of a network stack.
//
// WebKit's own code decides what a page needs (style sheets for <link rel=stylesheet> and @import, @font-face sources,
// images) and asks the document's requester for each. This requester does what WebKit's CachedResourceLoader and
// SubresourceLoader do between that request and the response, without a network, files or a frame:
//   - data: URLs are decoded here and need no hook;
//   - the Content-Security-Policy of the document is checked for each request and each redirect
//     (CachedResourceLoader::allowedByContentSecurityPolicy);
//   - the request is given to the host's hook through a margen_loader, with its kind, method, headers and, for a
//     cross-origin CORS request, its Origin;
//   - redirects (301, 302, 303, 307, 308 with a Location) are followed here, at most 20 in a row, with the CORS checks of
//     SubresourceLoader::checkRedirectionCrossOriginAccessControl;
//   - a cross-origin answer to a CORS request is checked with passesAccessControlCheck, and refused when it fails;
//   - the response and body are given to the cached resource as SubresourceLoader gives them (responseReceived,
//     finishLoading, finish), so style sheets, fonts and images are applied by WebKit's own clients.
// Fonts are always fetched in CORS mode, as CSS Fonts 4 ("font fetching requirements") asks.
//
// Answers are applied on the document thread when the owner calls poll(), never inside the hook.
#pragma once

#include <WebCore/ResourceRequester.h>
#include <WebCore/ResourceLoadDriver.h>
#include <margen/loader.h>
#include <wtf/Function.h>
#include <wtf/HashMap.h>
#include <wtf/RefCounted.h>
#include <wtf/WeakPtr.h>
#include <wtf/text/WTFString.h>

namespace WebCore {
class Document;
class WeakPtrImplWithEventTargetData;
class SecurityOrigin;
class KeepaliveRequestTracker;
}

namespace Margen {

class HostLoad;

class HostResourceRequester final : public RefCounted<HostResourceRequester>, public WebCore::ResourceRequester, private WebCore::ResourceLoadDriver {
public:
    struct Policy {
        // Check cross-origin CORS answers (Access-Control-Allow-Origin) and refuse those that fail.
        bool cors { true };
        // Check the document's Content-Security-Policy before each request and redirect.
        bool csp { true };
    };

    // `loader` is taken: the requester releases it when it is destroyed, which cancels what is still waiting. A null
    // loader is a document with no hook: only data: URLs load.
    static Ref<HostResourceRequester> create(WebCore::Document&, margen_loader*, Policy);
    ~HostResourceRequester();

    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // Applies the answers that have arrived; returns how many requests ended. Call it on the document thread.
    size_t poll();
    // Requests started and not ended (including fonts waiting to start), as the document's load event counts them.
    unsigned pendingCount() const { return m_requestCount; }
    // How many loads have ended so far, whatever way: when it has changed, the document may look different.
    uint64_t endedCount() const { return m_endedCount; }
    // The document's owner is going away: what is waiting ends as cancelled, without an event, and what the document asks
    // for later is refused. The loader is released now, though the document may live on and keep this requester.
    void close();
    // Called each time the count of pending requests drops to zero.
    void setWhenIdle(Function<void()>&& whenIdle) { m_whenIdle = WTF::move(whenIdle); }
    margen_loader* loader() const { return m_loader; }

    // A document made by a host from a URL (HTMLDocument::HostConstruction) has no frame, so WebKit gives it an opaque
    // origin and an empty policy. A host that loads the document from `url` gives it that URL's origin, as a browser
    // does when it commits a load; requests are then same-origin or cross-origin as they are on the web.
    static void giveDocumentTheOriginOfItsURL(WebCore::Document&);

    // WebCore::ResourceRequester
    bool isCachedResourceLoader() const final { return false; }
    WebCore::ResourceErrorOr<RefPtr<WebCore::CachedImage>> requestImage(WebCore::CachedResourceRequest&&, WebCore::ImageLoading) final;
    WebCore::ResourceErrorOr<Ref<WebCore::CachedCSSStyleSheet>> requestCSSStyleSheet(WebCore::CachedResourceRequest&&) final;
    WebCore::CachedResourceHandle<WebCore::CachedCSSStyleSheet> requestUserCSSStyleSheet(WebCore::CachedResourceRequest&&) final;
    WebCore::ResourceErrorOr<Ref<WebCore::CachedFont>> requestFont(WebCore::CachedResourceRequest&&, bool isSVG) final;
    WebCore::ResourceErrorOr<Ref<WebCore::CachedSVGDocument>> requestSVGDocument(WebCore::CachedResourceRequest&&) final;
#if ENABLE(XSLT)
    WebCore::ResourceErrorOr<Ref<WebCore::CachedXSLStyleSheet>> requestXSLStyleSheet(WebCore::CachedResourceRequest&&) final;
#endif
    WebCore::ResourceErrorOr<Ref<WebCore::CachedResource>> requestLinkResource(WebCore::CachedResourceType, WebCore::CachedResourceRequest&&) final;
    WebCore::ResourceErrorOr<Ref<WebCore::CachedResource>> preload(WebCore::CachedResourceType, WebCore::CachedResourceRequest&&) final;
    RefPtr<WebCore::CachedImage> createManuallyLoadedImage(WebCore::CachedResourceRequest&&, WebCore::Document&) final;
    void printAccessDeniedMessage(const URL&) const final { }
    bool loadXMLExternalEntity(const URL&, WebCore::ResourceResponse&, RefPtr<WebCore::SharedBuffer>&) final { return false; }
    bool imagesEnabled() const final { return true; }
    void incrementRequestCount(const WebCore::CachedResource&) final;
    void decrementRequestCount(const WebCore::CachedResource&) final;
    void notifyFinished(const WebCore::CachedResource&) final { }
    void clearPreloads(WebCore::ClearPreloadsMode) final { }
    void documentDidFinishLoadEvent() final { }
    void beginLoadFont(WebCore::CachedFont&) final;
    void fontLoadDone() final { }
    WebCore::Document* document() const final;
    void setDocument(WebCore::Document*) final;
    void suspendPendingRequests() final { }
    void resumePendingRequests() final { }

private:
    friend class HostLoad;
    HostResourceRequester(WebCore::Document&, margen_loader*, Policy);

    // WebCore::ResourceLoadDriver: CachedResource::load(*this) starts each load through these.
    bool mayStartLoad(const WebCore::CachedResource&, bool isBeaconOrPing, bool securityCheck) final;
    WebCore::CachePolicy cachePolicy(WebCore::CachedResourceType, const URL&) const final;
    void addExtraRequestFields(WebCore::ResourceRequest&) final { }
    WebCore::KeepaliveRequestTracker& keepaliveRequestTracker() final;
    bool usePingLoad() const final { return false; }
    void startPingLoad(WebCore::ResourceRequest&, const WebCore::HTTPHeaderMap&, const WebCore::ResourceLoaderOptions&, WebCore::ContentSecurityPolicyImposition, Function<void(const WebCore::ResourceError&, const WebCore::ResourceResponse&)>&&) final;
    void startResourceLoad(WebCore::CachedResource&, WebCore::ResourceRequest&&, const WebCore::ResourceLoaderOptions&, CompletionHandler<void(RefPtr<WebCore::ResourceLoadHandle>&&)>&&) final;
    bool shouldPerformImageLoad(const URL&) const final { return true; }
    RefPtr<WebCore::ResourceLoadScope> loadScope() const final { return nullptr; }
    RefPtr<const WebCore::ResourceSettingsHandle> settingsHandle() const final { return nullptr; }

    // The checks every request passes before a resource is made for it: a valid URL, the same-origin mode and the CSP.
    std::optional<WebCore::ResourceError> checkRequest(WebCore::CachedResourceType, WebCore::CachedResourceRequest&);
    bool allowedByContentSecurityPolicy(WebCore::CachedResourceType, const URL&, const WebCore::ResourceLoaderOptions&, bool afterRedirect, const URL& preRedirectURL) const;
    // Makes the resource of `type` for `request` and starts its load (fonts wait for beginLoadFont).
    WebCore::ResourceErrorOr<Ref<WebCore::CachedResource>> requestResource(WebCore::CachedResourceType, WebCore::CachedResourceRequest&&);

    void startHostRequest(HostLoad&);
    void finished(HostLoad&);
    void requestEnded();

    WeakPtr<WebCore::Document, WebCore::WeakPtrImplWithEventTargetData> m_document;
    margen_loader* m_loader { nullptr };
    Policy m_policy;
    unsigned m_requestCount { 0 };
    uint64_t m_endedCount { 0 };
    bool m_isClosed { false };
    Function<void()> m_whenIdle;
    // What the document already asked for and still uses, so that an address used twice is asked for once
    // (CachedResourceLoader's m_documentResources). Keyed by reuseKey().
    HashMap<String, WeakPtr<WebCore::CachedResource>> m_resources;
    RefPtr<WebCore::KeepaliveRequestTracker> m_keepaliveRequestTracker;
};

} // namespace Margen
