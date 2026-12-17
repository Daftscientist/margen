/*
 * Copyright (C) 2011 Google Inc. All rights reserved.
 * Copyright (C) 2016-2025 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
 *
 *     * Redistributions of source code must retain the above copyright
 * notice, this list of conditions and the following disclaimer.
 *     * Redistributions in binary form must reproduce the above
 * copyright notice, this list of conditions and the following disclaimer
 * in the documentation and/or other materials provided with the
 * distribution.
 *     * Neither the name of Google Inc. nor the names of its
 * contributors may be used to endorse or promote products derived from
 * this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 * A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */

#include "config.h"
#include "LinkLoader.h"

#include "CSSStyleSheet.h"
#include "CachedCSSStyleSheet.h"
#include "CachedResourceRequest.h"
#include "ContainerNode.h"
#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"
#include "Document.h"
#include "DocumentHost.h"
#include "ResourceRequester.h"
#include "CrossOriginAccessControl.h"
#include "PotentialAccessControlRequest.h"
#include "DefaultResourceLoadPriority.h"
#include "HTMLSrcsetParser.h"
#include "LinkHeader.h"
#include "LinkPreloadResourceClients.h"
#include "LinkRelAttribute.h"
#include "MIMETypeRegistry.h"
#include "MediaQueryParser.h"
#include "NodeRenderStyle.h"
#include "RenderElement.h"
#include "ResourceError.h"
#include "SecurityOrigin.h"
#include "Settings.h"
#include "StyleResolver.h"
#include <wtf/text/MakeString.h>

#if ENABLE(CONTENT_EXTENSIONS)
#include "CachedResourceLoader.h"
#include "DocumentLoader.h"
#include "DocumentPage.h"
#include "DocumentResourceLoader.h"
#include "FrameDestructionObserverInlines.h"
#include "FrameLoader.h"
#include "LoaderStrategy.h"
#include "LocalFrame.h"
#include "LocalFrameLoaderClient.h"
#include "LocalFrameView.h"
#include "PlatformStrategies.h"
#endif

namespace WebCore {

Ref<LinkLoader> LinkLoader::create(LinkLoaderClient& client)
{
    return adoptRef(*new LinkLoader(client));
}

LinkLoader::LinkLoader(LinkLoaderClient& client)
    : m_client(client)
{
}

LinkLoader::~LinkLoader()
{
    if (RefPtr cachedLinkResource = m_cachedLinkResource)
        cachedLinkResource->removeClient(*this);
    if (RefPtr client = m_preloadResourceClient)
        client->clear();
}

void LinkLoader::triggerEvents(const CachedResource& resource)
{
    RefPtr client = m_client.get();
    if (!client)
        return;

    if (resource.errorOccurred())
        client->linkLoadingErrored();
    else
        client->linkLoaded();
}

void LinkLoader::triggerError()
{
    if (RefPtr client = m_client.get())
        client->linkLoadingErrored();
}

void LinkLoader::notifyFinished(CachedResource& resource, const NetworkLoadMetrics&, LoadWillContinueInAnotherProcess)
{
    ASSERT_UNUSED(resource, m_cachedLinkResource.get() == &resource);

    RefPtr cachedLinkResource = m_cachedLinkResource;
    triggerEvents(*cachedLinkResource);

    cachedLinkResource->removeClient(*this);
    m_cachedLinkResource = nullptr;
}

void LinkLoader::loadLinksFromHeader(const String& headerValue, const URL& baseURL, Document& document, MediaAttributeCheck mediaAttributeCheck)
{
    if (headerValue.isEmpty())
        return;
    LinkHeaderSet headerSet(headerValue);
    for (auto& header : headerSet) {
        if (!header.valid() || header.url().isEmpty() || header.rel().isEmpty())
            continue;
        if ((mediaAttributeCheck == MediaAttributeCheck::MediaAttributeNotEmpty && !header.isViewportDependent())
            || (mediaAttributeCheck == MediaAttributeCheck::MediaAttributeEmpty && header.isViewportDependent())) {
                continue;
        }

        LinkRelAttribute relAttribute(document, header.rel());
        URL url(baseURL, header.url());
        // Sanity check to avoid re-entrancy here.
        if (equalIgnoringFragmentIdentifier(url, baseURL))
            continue;

        auto fetchPriority = RequestPriority::Auto;
        if (header.fetchPriority() == "high"_s)
            fetchPriority = RequestPriority::High;
        else if (header.fetchPriority() == "low"_s)
            fetchPriority = RequestPriority::Low;
        LinkLoadParameters params { relAttribute, url, header.as(), header.media(), header.mimeType(), header.crossOrigin(), header.imageSrcSet(), header.imageSizes(), header.nonce(),
            parseReferrerPolicy(header.referrerPolicy(), ReferrerPolicySource::ReferrerPolicyAttribute).value_or(ReferrerPolicy::EmptyString), fetchPriority };

        preconnectIfNeeded(params, document);
        preloadIfNeeded(params, document, nullptr);
    }
}

std::optional<CachedResource::Type> LinkLoader::resourceTypeFromAsAttribute(const String& as, Document& document, ShouldLog shouldLogError, IsModulePreload isModulePreload)
{
    if (equalLettersIgnoringASCIICase(as, "fetch"_s))
        return CachedResource::Type::RawResource;
    auto destination = parseFetchDestination(as);
    if (!destination) {
        if (shouldLogError == ShouldLog::Yes)
            document.addConsoleMessage(MessageSource::Other, MessageLevel::Error, "<link rel=preload> must have a valid `as` value"_s);
        return std::nullopt;
    }
    switch (*destination) {
    case FetchOptions::Destination::EmptyString:
        if (shouldLogError == ShouldLog::Yes)
            document.addConsoleMessage(MessageSource::Other, MessageLevel::Error, "<link rel=preload> cannot have the empty string as `as` value"_s);
        return std::nullopt;
    case FetchOptions::Destination::Audio:
        if (document.settings().mediaPreloadingEnabled())
            return CachedResource::Type::MediaResource;
        return std::nullopt;
    case FetchOptions::Destination::Audioworklet:
        return CachedResource::Type::Script;
    case FetchOptions::Destination::Document:
        return std::nullopt;
    case FetchOptions::Destination::Embed:
        return std::nullopt;
    case FetchOptions::Destination::Environmentmap:
        return std::nullopt;
    case FetchOptions::Destination::Font:
        return CachedResource::Type::FontResource;
    case FetchOptions::Destination::Image:
        return CachedResource::Type::ImageResource;
    case FetchOptions::Destination::Iframe:
        return std::nullopt;
    case FetchOptions::Destination::Json:
        if (isModulePreload == IsModulePreload::Yes)
            return CachedResource::Type::JSON;
        if (shouldLogError == ShouldLog::Yes)
            document.addConsoleMessage(MessageSource::Other, MessageLevel::Error, "<link rel=preload> does not support `json` as `as` value"_s);
        return std::nullopt;
    case FetchOptions::Destination::Manifest:
        return std::nullopt;
    case FetchOptions::Destination::Model:
        return std::nullopt;
    case FetchOptions::Destination::Object:
        return std::nullopt;
    case FetchOptions::Destination::Paintworklet:
        return CachedResource::Type::Script;
    case FetchOptions::Destination::Report:
        return std::nullopt;
    case FetchOptions::Destination::Script:
        return CachedResource::Type::Script;
    case FetchOptions::Destination::Serviceworker:
        return CachedResource::Type::Script;
    case FetchOptions::Destination::Sharedworker:
        return CachedResource::Type::Script;
    case FetchOptions::Destination::Speculationrules:
        return CachedResource::Type::Script;
    case FetchOptions::Destination::Style:
        return CachedResource::Type::CSSStyleSheet;
    case FetchOptions::Destination::Track:
#if ENABLE(VIDEO)
        return CachedResource::Type::TextTrackResource;
#else
        return std::nullopt;
#endif
    case FetchOptions::Destination::Video:
        if (document.settings().mediaPreloadingEnabled())
            return CachedResource::Type::MediaResource;
        return std::nullopt;
    case FetchOptions::Destination::Worker:
        return CachedResource::Type::Script;
    case FetchOptions::Destination::Xslt:
        return std::nullopt;
    }
    return std::nullopt;
}

static RefPtr<LinkPreloadResourceClient> createLinkPreloadResourceClient(CachedResource& resource, LinkLoader& loader, Document& document)
{
    switch (resource.type()) {
    case CachedResource::Type::ImageResource:
        return LinkPreloadImageResourceClient::create(loader, downcast<CachedImage>(resource));
    case CachedResource::Type::JSON:
    case CachedResource::Type::Script:
        return LinkPreloadDefaultResourceClient::create(loader, downcast<CachedScript>(resource));
    case CachedResource::Type::CSSStyleSheet:
        return LinkPreloadStyleResourceClient::create(loader, downcast<CachedCSSStyleSheet>(resource));
    case CachedResource::Type::FontResource:
        return LinkPreloadFontResourceClient::create(loader, downcast<CachedFont>(resource));
#if ENABLE(VIDEO)
    case CachedResource::Type::TextTrackResource:
        return LinkPreloadDefaultResourceClient::create(loader, downcast<CachedTextTrack>(resource));
#endif
    case CachedResource::Type::MediaResource:
        ASSERT_UNUSED(document, document.settings().mediaPreloadingEnabled());
        [[fallthrough]];
    case CachedResource::Type::RawResource:
        return LinkPreloadRawResourceClient::create(loader, downcast<CachedRawResource>(resource));
    case CachedResource::Type::MainResource:
    case CachedResource::Type::Icon:
    case CachedResource::Type::SVGFontResource:
    case CachedResource::Type::SVGDocumentResource:
#if ENABLE(XSLT)
    case CachedResource::Type::XSLStyleSheet:
#endif
    case CachedResource::Type::Beacon:
    case CachedResource::Type::Ping:
    case CachedResource::Type::LinkPrefetch:
#if ENABLE(APPLICATION_MANIFEST)
    case CachedResource::Type::ApplicationManifest:
#endif
#if ENABLE(MODEL_ELEMENT)
    case CachedResource::Type::EnvironmentMapResource:
    case CachedResource::Type::ModelResource:
#endif
        // None of these values is currently supported as an `as` value.
        ASSERT_NOT_REACHED();
    }
    return nullptr;
}

bool LinkLoader::isSupportedType(CachedResource::Type resourceType, const String& mimeType, Document& document)
{
    if (mimeType.isEmpty())
        return true;
    switch (resourceType) {
    case CachedResource::Type::ImageResource:
        return MIMETypeRegistry::isSupportedImageVideoOrSVGMIMEType(mimeType);
    case CachedResource::Type::JSON:
        return MIMETypeRegistry::isSupportedJSONMIMEType(mimeType);
    case CachedResource::Type::Script:
        return MIMETypeRegistry::isSupportedJavaScriptMIMEType(mimeType);
    case CachedResource::Type::CSSStyleSheet:
        return MIMETypeRegistry::isSupportedStyleSheetMIMEType(mimeType);
    case CachedResource::Type::FontResource:
        return MIMETypeRegistry::isSupportedFontMIMEType(mimeType);
    case CachedResource::Type::MediaResource:
        if (!document.settings().mediaPreloadingEnabled())
            ASSERT_NOT_REACHED();
        return MIMETypeRegistry::isSupportedMediaMIMEType(mimeType);
#if ENABLE(VIDEO)
    case CachedResource::Type::TextTrackResource:
        return MIMETypeRegistry::isSupportedTextTrackMIMEType(mimeType);
#endif
    case CachedResource::Type::RawResource:
#if ENABLE(APPLICATION_MANIFEST)
    case CachedResource::Type::ApplicationManifest:
#endif
        return true;
    default:
        ASSERT_NOT_REACHED();
    }
    return false;
}

void LinkLoader::preconnectIfNeeded(const LinkLoadParameters& params, Document& document)
{
    if (!params.relAttribute.isLinkPreconnect || !params.href.isValid() || !params.href.protocolIsInHTTPFamily() || !document.boundHost())
        return;

    ResourceRequest request { URL { params.href } };
#if ENABLE(CONTENT_EXTENSIONS)
    RefPtr page = document.page();
    RefPtr documentLoader = document.loader();
    RefPtr frame = document.frame();
    RefPtr userContentProvider = frame ? frame->userContentProvider() : nullptr;
    if (page && documentLoader && userContentProvider) {
        auto results = userContentProvider->processContentRuleListsForLoad(*page, params.href, ContentExtensions::ResourceType::Ping, *documentLoader);
        if (results.shouldBlock())
            return;
        ContentExtensions::applyResultsToRequest(WTF::move(results), page.get(), request);
    }
#endif

    ASSERT(document.settings().linkPreconnectEnabled());
    StoredCredentialsPolicy storageCredentialsPolicy = StoredCredentialsPolicy::Use;
    if (equalLettersIgnoringASCIICase(params.crossOrigin, "anonymous"_s) && !protect(document.securityOrigin())->isSameOriginDomain(SecurityOrigin::create(params.href)))
        storageCredentialsPolicy = StoredCredentialsPolicy::DoNotUse;
    RefPtr host = document.boundHost();
    host->preconnect(WTF::move(request), storageCredentialsPolicy, [weakDocument = WeakPtr { document }, href = params.href](ResourceError error) {
        RefPtr document = weakDocument.get();
        if (!document)
            return;

        if (!error.isNull())
            document->addConsoleMessage(MessageSource::Network, MessageLevel::Error, makeString("Failed to preconnect to "_s, href.string(), ". Error: "_s, error.localizedDescription()));
        else
            document->addConsoleMessage(MessageSource::Network, MessageLevel::Info, makeString("Successfully preconnected to "_s, href.string()));
    });
}

RefPtr<LinkPreloadResourceClient> LinkLoader::preloadIfNeeded(const LinkLoadParameters& params, Document& document, LinkLoader* loader)
{
    std::optional<CachedResource::Type> type;
    RefPtr host = document.boundHost();
    if (!host || host->document() != &document || !host->hasDocumentLoader())
        return nullptr;

    if (params.relAttribute.isLinkModulePreload) {
        type = LinkLoader::resourceTypeFromAsAttribute(params.as, document, ShouldLog::No, IsModulePreload::Yes);
        if (!type)
            type = CachedResource::Type::Script;
        if (type && type != CachedResource::Type::Script && type != CachedResource::Type::JSON) {
            if (loader)
                loader->triggerError();
            return nullptr;
        }
    } else if (params.relAttribute.isLinkPreload) {
        ASSERT(document.settings().linkPreloadEnabled());
        type = LinkLoader::resourceTypeFromAsAttribute(params.as, document, ShouldLog::Yes);
    }

    if (!type)
        return nullptr;

    URL url;
    if (type == CachedResource::Type::ImageResource && !params.imageSrcSet.isEmpty()) {
        auto sourceSize = DOMLayerRegistry::style().parseSizesAttribute(document, params.imageSizes).effectiveSize;
        auto candidate = bestFitSourceForImageAttributes(document.deviceScaleFactor(), params.href.string(), params.imageSrcSet, sourceSize);
        url = document.encodingParseURL(URL({ }, candidate.string.toString()).string());
    } else
        url = document.encodingParseURL(params.href.string());

    if (!url.isValid()) {
        if (params.relAttribute.isLinkModulePreload)
            document.addConsoleMessage(MessageSource::Other, MessageLevel::Error, "<link rel=modulepreload> has an invalid `href` value"_s);
        else if (params.imageSrcSet.isEmpty())
            document.addConsoleMessage(MessageSource::Other, MessageLevel::Error, "<link rel=preload> has an invalid `href` value"_s);
        else
            document.addConsoleMessage(MessageSource::Other, MessageLevel::Error, "<link rel=preload> has an invalid `imagesrcset` value"_s);
        return nullptr;
    }
    auto queries = MQ::MediaQueryParser::parse(params.media, document.cssParserContext());
    if (!DOMLayerRegistry::style().evaluateMediaQueryList(document, screenAtom(), queries))
        return nullptr;
    if (!isSupportedType(type.value(), params.mimeType, document))
        return nullptr;

    auto options = ResourceRequester::defaultOptions();
    options.referrerPolicy = params.referrerPolicy;
    options.fetchPriority = params.fetchPriority;
    options.nonce = params.nonce;

    auto linkRequest = [&]() {
        if (params.relAttribute.isLinkModulePreload) {
            options.mode = FetchOptions::Mode::Cors;
            options.credentials = equalLettersIgnoringASCIICase(params.crossOrigin, "use-credentials"_s) ? FetchOptions::Credentials::Include : FetchOptions::Credentials::SameOrigin;
            CachedResourceRequest cachedRequest { ResourceRequest { WTF::move(url) }, WTF::move(options) };
            Ref securityOrigin = document.securityOrigin();
            cachedRequest.setOrigin(securityOrigin.get());
            updateRequestForAccessControl(cachedRequest.resourceRequest(), securityOrigin.get(), options.storedCredentialsPolicy);
            return cachedRequest;
        }
        return createPotentialAccessControlRequest(WTF::move(url), WTF::move(options), document, params.crossOrigin);
    }();
    linkRequest.setPriority(DefaultResourceLoadPriority::forResourceType(type.value()));
    linkRequest.setInitiatorType("link"_s);
    linkRequest.setIgnoreForRequestCount(true);
    linkRequest.setIsLinkPreload();
    if (params.relAttribute.isLinkModulePreload)
        linkRequest.setIsLinkModulePreload();

    RefPtr<CachedResource> cachedLinkResource;
    if (auto result = protect(document.resourceRequester())->preload(type.value(), WTF::move(linkRequest)))
        cachedLinkResource = WTF::move(result.value());

    if (cachedLinkResource && cachedLinkResource->type() != *type)
        return nullptr;

    if (cachedLinkResource && loader)
        return createLinkPreloadResourceClient(*cachedLinkResource, *loader, document);

    if (loader)
        loader->triggerError();
    return nullptr;
}

void LinkLoader::prefetchIfNeeded(const LinkLoadParameters& params, Document& document)
{
    if (!params.href.isValid() || !document.boundHost())
        return;

    ASSERT(document.settings().linkPrefetchEnabled());
    std::optional<ResourceLoadPriority> priority;
    CachedResource::Type type = CachedResource::Type::LinkPrefetch;

    if (RefPtr resource = std::exchange(m_cachedLinkResource, nullptr))
        resource->removeClient(*this);

    // FIXME: Add further prefetch restrictions/limitations:
    // - third-party iframes cannot trigger prefetches
    // - Number of prefetches of a given page is limited (to 1 maybe?)
    ResourceLoaderOptions options = ResourceRequester::defaultOptions();
    options.contentSecurityPolicyImposition = ContentSecurityPolicyImposition::DoPolicyCheck;
    options.certificateInfoPolicy = CertificateInfoPolicy::IncludeCertificateInfo;
    options.credentials = FetchOptions::Credentials::SameOrigin;
    options.redirect = FetchOptions::Redirect::Manual;
    options.mode = FetchOptions::Mode::Navigate;
    options.cachingPolicy = CachingPolicy::DisallowCaching;
    options.referrerPolicy = params.referrerPolicy;
    options.nonce = params.nonce;
    if (auto result = protect(document.resourceRequester())->requestLinkResource(type, CachedResourceRequest(ResourceRequest { document.encodingParseURL(params.href.string()) }, options, priority)))
        m_cachedLinkResource = WTF::move(result.value());
    else
        m_cachedLinkResource = nullptr;
    if (RefPtr cachedLinkResource = m_cachedLinkResource)
        cachedLinkResource->addClient(*this);
}

void LinkLoader::cancelLoad()
{
    if (RefPtr client = m_preloadResourceClient)
        client->clear();
}

void LinkLoader::loadLink(const LinkLoadParameters& params, Document& document)
{
    if (params.relAttribute.isDNSPrefetch) {
        if (RefPtr host = document.boundHost())
            host->prefetchDNSIfNeeded(params.href);
    } else if (params.relAttribute.isLinkPreconnect)
        preconnectIfNeeded(params, document);
    else if (params.relAttribute.isLinkPrefetch) {
        prefetchIfNeeded(params, document);
        return;
    }

    if (RefPtr client = m_client.get(); client && client->shouldLoadLink()) {
        auto resourceClient = preloadIfNeeded(params, document, this);
        if (RefPtr client = m_preloadResourceClient)
            client->clear();
        if (resourceClient)
            m_preloadResourceClient = WTF::move(resourceClient);
    }
}


// G3 Z2 (M1): dom reaches the loader through LinkLoadingService (dom/LinkLoaderHandle.h); registerEngineDOMLayers() installs this one.
namespace {

class EngineLinkLoaderHandle final : public LinkLoaderHandle {
public:
    explicit EngineLinkLoaderHandle(LinkLoaderClient& client)
        : m_loader(LinkLoader::create(client))
    {
    }

    void loadLink(const LinkLoadParameters& parameters, Document& document) final { m_loader->loadLink(parameters, document); }
    void cancelLoad() final { m_loader->cancelLoad(); }

private:
    const Ref<LinkLoader> m_loader;
};

class EngineLinkLoadingService final : public LinkLoadingService {
public:
    std::unique_ptr<LinkLoaderHandle> createLinkLoader(LinkLoaderClient& client) final { return makeUniqueWithoutFastMallocCheck<EngineLinkLoaderHandle>(client); }
    void loadLinksFromHeader(const String& headerValue, const URL& baseURL, Document& document, LinkMediaAttributeCheck check) final
    {
        LinkLoader::loadLinksFromHeader(headerValue, baseURL, document, check);
    }
};

} // namespace

void registerLinkLoading()
{
    static NeverDestroyed<EngineLinkLoadingService> service;
    DOMLayerRegistry::registerLinkLoading(service.get());
}

}
