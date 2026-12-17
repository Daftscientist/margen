/*
    Copyright (C) 1998 Lars Knoll (knoll@mpi-hd.mpg.de)
    Copyright (C) 2001 Dirk Mueller <mueller@kde.org>
    Copyright (C) 2004, 2005, 2006, 2007, 2008, 2009, 2010, 2011 Apple Inc. All rights reserved.
    Copyright (C) 2009 Torch Mobile Inc. http://www.torchmobile.com/

    This library is free software; you can redistribute it and/or
    modify it under the terms of the GNU Library General Public
    License as published by the Free Software Foundation; either
    version 2 of the License, or (at your option) any later version.

    This library is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
    Library General Public License for more details.

    You should have received a copy of the GNU Library General Public License
    along with this library; see the file COPYING.LIB.  If not, write to
    the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
    Boston, MA 02110-1301, USA.

    This class provides all functionality needed for loading images, style sheets and html
    pages from the web. It has a memory cache for these objects.
*/

#pragma once
#include <WebCore/ResourceRequester.h>

#include <WebCore/ResourceErrorOr.h>

#include <WebCore/ClearPreloadsMode.h>

#include <WebCore/ImageLoadingTypes.h>

#include <WebCore/CachedRawResource.h>
#include <WebCore/CachedResource.h>
#include <WebCore/CachedResourceHandle.h>
#include <WebCore/CachedResourceRequest.h>
#include <WebCore/ContentSecurityPolicy.h>
#include <WebCore/Document.h>
#include <WebCore/KeepaliveRequestTracker.h>
#include <WebCore/MixedContentChecker.h>
#include <WebCore/ResourceLoadDriver.h>
#include <WebCore/Timer.h>
#include <wtf/CheckedPtr.h>
#include <wtf/Expected.h>
#include <wtf/HashMap.h>
#include <wtf/ListHashSet.h>
#include <wtf/RefCountedAndCanMakeWeakPtr.h>
#include <wtf/RobinHoodHashSet.h>
#include <wtf/text/StringHash.h>

namespace WebCore {

#if ENABLE(APPLICATION_MANIFEST)
class CachedApplicationManifest;
#endif
class CachedCSSStyleSheet;
class CachedSVGDocument;
class CachedFont;
class CachedImage;
class CachedRawResource;
class CachedScript;
#if ENABLE(VIDEO)
class CachedTextTrack;
#endif
class CachedXSLStyleSheet;
class Document;
class DocumentLoader;
class FrameLoader;
class ImageLoader;
class LocalFrame;
class Page;
class SVGImage;
class Settings;



enum class CachePolicy : uint8_t;

enum class FetchMetadataSite : uint8_t { None, SameOrigin, SameSite, CrossSite };

const String& convertEnumerationToString(FetchMetadataSite);

// The CachedResourceLoader provides a per-context interface to the MemoryCache
// and enforces a bunch of security checks and rules for resource revalidation.
// Its lifetime is roughly per-DocumentLoader, in that it is generally created
// in the DocumentLoader constructor and loses its ability to generate network
// requests when the DocumentLoader is destroyed. Documents also hold a 
// RefPtr<CachedResourceLoader> for their lifetime (and will create one if they
// are initialized without a Frame), so a Document can keep a CachedResourceLoader
// alive past detach if scripts still reference the Document.
class CachedResourceLoader : public RefCounted<CachedResourceLoader>, public ResourceRequester, public ResourceLoadDriver {
    WTF_MAKE_NONCOPYABLE(CachedResourceLoader); WTF_DEPRECATED_MAKE_FAST_ALLOCATED_WITH_HEAP_IDENTIFIER(CachedResourceLoader, Loader);
friend class ImageLoader;
friend class ResourceCacheValidationSuppressor;

public:
    bool isCachedResourceLoader() const final { return true; }
    void ref() const final { RefCounted<CachedResourceLoader>::ref(); }
    void deref() const final { RefCounted<CachedResourceLoader>::deref(); }
    CachedResourceHandle<CachedCSSStyleSheet> requestUserCSSStyleSheet(CachedResourceRequest&&) final;

    static Ref<CachedResourceLoader> create(DocumentLoader* documentLoader) { return adoptRef(*new CachedResourceLoader(documentLoader)); }
    ~CachedResourceLoader();

    ResourceErrorOr<RefPtr<CachedImage>> requestImage(CachedResourceRequest&&, ImageLoading = ImageLoading::Immediate) final;
    ResourceErrorOr<Ref<CachedCSSStyleSheet>> requestCSSStyleSheet(CachedResourceRequest&&) final;
    CachedResourceHandle<CachedCSSStyleSheet> requestUserCSSStyleSheet(Page&, CachedResourceRequest&&);
    ResourceErrorOr<Ref<CachedScript>> requestScript(CachedResourceRequest&&);
    ResourceErrorOr<Ref<CachedFont>> requestFont(CachedResourceRequest&&, bool isSVG) final;
    ResourceErrorOr<Ref<CachedRawResource>> requestMedia(CachedResourceRequest&&);
    ResourceErrorOr<Ref<CachedRawResource>> requestIcon(CachedResourceRequest&&);
    ResourceErrorOr<Ref<CachedRawResource>> requestBeaconResource(CachedResourceRequest&&);
    ResourceErrorOr<Ref<CachedRawResource>> requestPingResource(CachedResourceRequest&&);
    ResourceErrorOr<Ref<CachedRawResource>> requestMainResource(CachedResourceRequest&&);
    ResourceErrorOr<Ref<CachedSVGDocument>> requestSVGDocument(CachedResourceRequest&&) final;
#if ENABLE(XSLT)
    ResourceErrorOr<Ref<CachedXSLStyleSheet>> requestXSLStyleSheet(CachedResourceRequest&&) final;
#endif
    ResourceErrorOr<Ref<CachedResource>> requestLinkResource(CachedResource::Type, CachedResourceRequest&&) final;
#if ENABLE(VIDEO)
    ResourceErrorOr<Ref<CachedTextTrack>> requestTextTrack(CachedResourceRequest&&);
#endif
#if ENABLE(APPLICATION_MANIFEST)
    ResourceErrorOr<Ref<CachedApplicationManifest>> requestApplicationManifest(CachedResourceRequest&&);
#endif
#if ENABLE(MODEL_ELEMENT)
    ResourceErrorOr<Ref<CachedRawResource>> requestEnvironmentMapResource(CachedResourceRequest&&);
    ResourceErrorOr<Ref<CachedRawResource>> requestModelResource(CachedResourceRequest&&);
#endif

    // Called to load Web Worker main script, Service Worker main script, importScripts(), XHR,
    // EventSource, Fetch, and App Cache.
    ResourceErrorOr<Ref<CachedRawResource>> requestRawResource(CachedResourceRequest&&);

    // Logs an access denied message to the console for the specified URL.
    void printAccessDeniedMessage(const URL& url) const final;
    bool loadXMLExternalEntity(const URL&, ResourceResponse&, RefPtr<SharedBuffer>&) final;

    WEBCORE_EXPORT CachedResource* cachedResource(const String& url) const;
    CachedResource* cachedResource(const URL& url) const;

    typedef HashMap<String, CachedResourceHandle<CachedResource>> DocumentResourceMap;
    const DocumentResourceMap& allCachedResources() const LIFETIME_BOUND { return m_documentResources; }

    void notifyFinished(const CachedResource&) final;
    Vector<Ref<SVGImage>> allCachedSVGImages() const;

    bool autoLoadImages() const { return m_autoLoadImages; }
    void setAutoLoadImages(bool);

    bool imagesEnabled() const final { return m_imagesEnabled; }
    void setImagesEnabled(bool);

    bool shouldDeferImageLoad(const URL&) const;
    bool shouldPerformImageLoad(const URL&) const final;
    
    CachePolicy cachePolicy(CachedResource::Type, const URL&) const final;

    // The refusal reasons of mayStartLoad and the state that decides them (PR #58 L5): mayStartLoad reads the state from the
    // frame and the documents, refusalToStartLoad decides, so the plumbing check drives every state against the real code.
    enum class LoadStartRefusal : uint8_t { AboutToEnterBackForwardCache, InBackForwardCache, DocumentInBackForwardCache, ProvisionalFrame, NoActiveDocumentLoader, ActiveDocumentLoaderStopping };
    struct LoadStartState {
        enum class BackForwardCache : uint8_t { Not, AboutToEnter, In };
        BackForwardCache topDocument { BackForwardCache::Not }; // Not when the main frame has no document
        BackForwardCache document { BackForwardCache::Not }; // Not when the loader has no document
        bool frameIsProvisional { false };
        bool hasActiveDocumentLoader { true };
        bool activeDocumentLoaderIsStopping { false };
    };
    static std::optional<LoadStartRefusal> refusalToStartLoad(const LoadStartState&, bool isBeaconOrPing, bool securityCheck);
    // The state as the frame and the documents report it now; none when the loader has no frame.
    std::optional<LoadStartState> loadStartState() const;

    // ResourceLoadDriver (G2 L): the loading runtime that CachedResource::load and CachedImage::load ask for the frame,
    // document, loader strategy and page state they used to reach directly.
    bool mayStartLoad(const CachedResource&, bool isBeaconOrPing, bool securityCheck) final;
    void addExtraRequestFields(ResourceRequest&) final;
    bool usePingLoad() const final;
    void startPingLoad(ResourceRequest&, const HTTPHeaderMap& originalHeaders, const ResourceLoaderOptions&, ContentSecurityPolicyImposition, Function<void(const ResourceError&, const ResourceResponse&)>&&) final;
    void startResourceLoad(CachedResource&, ResourceRequest&&, const ResourceLoaderOptions&, CompletionHandler<void(RefPtr<ResourceLoadHandle>&&)>&&) final;
    RefPtr<ResourceLoadScope> loadScope() const final;
    const Settings* settings() const;
    RefPtr<const ResourceSettingsHandle> settingsHandle() const final;
    
    LocalFrame* NODELETE frame() const; // Can be null
    Document* document() const final { return m_document.get(); } // Can be null
    void setDocument(Document*) final;
    void NODELETE clearDocumentLoader();
    void loadDone(LoadCompletionType, bool shouldPerformPostLoadActions = true);
    void beginLoadFont(CachedFont&) final;
    void fontLoadDone() final;

    WEBCORE_EXPORT void garbageCollectDocumentResources();

    void NODELETE incrementRequestCount(const CachedResource&) final;
    void NODELETE decrementRequestCount(const CachedResource&) final;
    int requestCount() const { return m_requestCount; }

    WEBCORE_EXPORT bool isPreloaded(const String& urlString) const;
    using ClearPreloadsMode = WebCore::ClearPreloadsMode;
    void clearPreloads(ClearPreloadsMode) final;
    ResourceErrorOr<Ref<CachedResource>> preload(CachedResource::Type, CachedResourceRequest&&) final;
    RefPtr<CachedImage> createManuallyLoadedImage(CachedResourceRequest&&, Document&) final;
    void printPreloadStats();
    void warnUnusedPreloads();
    void stopUnusedPreloadsTimer();
    void suspendPendingRequests() final;
    void resumePendingRequests() final;

    bool updateRequestAfterRedirection(CachedResource::Type, ResourceRequest&, const ResourceLoaderOptions&, FetchMetadataSite, const URL& preRedirectURL, const URL& lastRedirectURL);
    bool allowedByContentSecurityPolicy(CachedResource::Type, const URL&, const ResourceLoaderOptions&, ContentSecurityPolicy::RedirectResponseReceived, const URL& preRedirectURL = URL(), bool shouldReportViolationAsConsoleMessage = true) const;

    static const ResourceLoaderOptions& defaultCachedResourceOptions();

    void documentDidFinishLoadEvent() final;


    KeepaliveRequestTracker& keepaliveRequestTracker() final { return m_keepaliveRequestTracker.get(); }

    Vector<CachedResourceHandle<CachedResource>> visibleResourcesToPrioritize();

    static FetchMetadataSite computeFetchMetadataSite(const ResourceRequest&, CachedResource::Type, FetchOptions::Mode, const LocalFrame&, bool isDirectlyUserInitiatedRequest, const DocumentLoader* = nullptr);
    static FetchMetadataSite computeFetchMetadataSiteAfterRedirection(const ResourceRequest&, CachedResource::Type, FetchOptions::Mode, const SecurityOrigin& originalOrigin, FetchMetadataSite originalSite, bool isDirectlyUserInitiatedRequest);

private:
    explicit CachedResourceLoader(DocumentLoader*);

    enum class ForPreload : bool { No, Yes };

    ResourceErrorOr<Ref<CachedResource>> requestResource(CachedResource::Type, CachedResourceRequest&&, ForPreload = ForPreload::No, ImageLoading = ImageLoading::Immediate);
    Ref<CachedResource> revalidateResource(CachedResourceRequest&&, CachedResource&);

    enum class MayAddToMemoryCache : bool { No, Yes };
    Ref<CachedResource> loadResource(CachedResource::Type, PAL::SessionID, CachedResourceRequest&&, const CookieJar&, const Settings&, MayAddToMemoryCache);

    void prepareFetch(CachedResource::Type, CachedResourceRequest&);
    void updateHTTPRequestHeaders(FrameLoader&, CachedResource::Type, CachedResourceRequest&);

    bool canRequest(CachedResource::Type, const URL&, const ResourceLoaderOptions&, ForPreload, MixedContentChecker::IsUpgradable, bool isLinkPreload);

    enum RevalidationPolicy { Use, Revalidate, Reload, Load };
    RevalidationPolicy determineRevalidationPolicy(CachedResource::Type, CachedResourceRequest&, CachedResource* existingResource, ForPreload, ImageLoading) const;

    bool shouldUpdateCachedResourceWithCurrentRequest(const CachedResource&, const CachedResourceRequest&);
    Ref<CachedResource> updateCachedResourceWithCurrentRequest(const CachedResource&, CachedResourceRequest&&, PAL::SessionID, const CookieJar&, const Settings&);

    bool shouldContinueAfterNotifyingLoadedFromMemoryCache(const CachedResourceRequest&, CachedResource&, ResourceError&);
    bool checkInsecureContent(CachedResource::Type, const URL&, MixedContentChecker::IsUpgradable) const;

    void performPostLoadActions();

    ImageLoading NODELETE clientDefersImage(const URL&) const;
    void reloadImagesIfNotDeferred();

    bool canRequestAfterRedirection(CachedResource::Type, const URL&, const ResourceLoaderOptions&, const URL& preRedirectURL) const;
    bool canRequestInContentDispositionAttachmentSandbox(CachedResource::Type, const URL&) const;

    MemoryCompactRobinHoodHashSet<URL> m_validatedURLs;
    MemoryCompactRobinHoodHashSet<URL> m_cachedSVGImagesURLs;
    mutable DocumentResourceMap m_documentResources;
    WeakPtr<Document, WeakPtrImplWithEventTargetData> m_document;
    // The resload scope token of m_document (ResourceLoadDriver::loadScope): created on first use, dropped when another
    // document is bound, so it lives and dies with the binding and no process-wide table is needed (PR #58 L4).
    mutable RefPtr<ResourceLoadScope> m_loadScope;
    SingleThreadWeakPtr<DocumentLoader> m_documentLoader;

    int m_requestCount { 0 };

    std::unique_ptr<ListHashSet<RefPtr<CachedResource>>> m_preloads;
    Timer m_unusedPreloadsTimer;

    Timer m_garbageCollectDocumentResourcesTimer;

    const Ref<KeepaliveRequestTracker> m_keepaliveRequestTracker;

    bool m_autoLoadImages { true };
    bool m_imagesEnabled { true };
    bool m_allowStaleResources { false };
};

class ResourceCacheValidationSuppressor {
    WTF_MAKE_NONCOPYABLE(ResourceCacheValidationSuppressor);
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED_WITH_HEAP_IDENTIFIER(ResourceCacheValidationSuppressor, Loader);
public:
    ResourceCacheValidationSuppressor(CachedResourceLoader& loader)
        : m_loader(loader)
        , m_previousState(loader.m_allowStaleResources)
    {
        m_loader->m_allowStaleResources = true;
    }
    ~ResourceCacheValidationSuppressor()
    {
        m_loader->m_allowStaleResources = m_previousState;
    }
private:
    WeakRef<CachedResourceLoader> m_loader;
    bool m_previousState;
};

} // namespace WebCore

SPECIALIZE_TYPE_TRAITS_BEGIN(WebCore::CachedResourceLoader)
    static bool isType(const WebCore::ResourceRequester& requester) { return requester.isCachedResourceLoader(); }
SPECIALIZE_TYPE_TRAITS_END()
