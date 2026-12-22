// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "MargenLoaderStrategy.h"

#include "MargenResources.h"
#include <cstdio>
#include <cstdlib>
#include <WebCore/CachedResource.h>
#include <WebCore/HTTPHeaderNames.h>
#include <WebCore/HTTPParsers.h>
#include <WebCore/LoaderStrategy.h>
#include <WebCore/NetworkLoadMetrics.h>
#include <WebCore/ResourceError.h>
#include <WebCore/ResourceResponse.h>
#include <WebCore/SharedBuffer.h>
#include <WebCore/SubresourceLoader.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/RunLoop.h>
#include <wtf/URL.h>
#include <wtf/text/WTFString.h>

namespace Margen {

using namespace WebCore;

static ResourceProviderFunction& provider()
{
    static ResourceProviderFunction instance;
    return instance;
}

void setResourceProvider(ResourceProviderFunction newProvider)
{
    provider() = std::move(newProvider);
}

namespace {

ResourceKind kindFor(CachedResource::Type type)
{
    switch (type) {
    case CachedResource::Type::MainResource:
        return ResourceKind::Document;
    case CachedResource::Type::ImageResource:
    case CachedResource::Type::Icon:
        return ResourceKind::Image;
    case CachedResource::Type::CSSStyleSheet:
        return ResourceKind::Stylesheet;
    case CachedResource::Type::FontResource:
    case CachedResource::Type::SVGFontResource:
        return ResourceKind::Font;
    default:
        return ResourceKind::Other;
    }
}

// Every subresource load this strategy starts, until WebCore reports it finished. Loads made by documents other
// than the page's main document (an SVG image's internal document loading its own images and fonts) are not in the
// main document's CachedResourceLoader count, so the settle step waits on this list too.
static Vector<Ref<SubresourceLoader>>& inFlightLoaders()
{
    static NeverDestroyed<Vector<Ref<SubresourceLoader>>> loaders;
    return loaders.get();
}

// Serves one subresource from the provider. Runs from the run loop, never inside loadResource(),
// so WebCore has finished wiring the loader to its CachedResource before data arrives.
void deliver(SubresourceLoader& loader)
{
    URL url = loader.url();
    if (getenv("MARGEN_TRACE"))
        fprintf(stderr, "margen: deliver %s\n", url.string().utf8().data());

    // data: URLs are decoded by WebCore itself, as WebKit's own embedders do.
    if (url.protocolIsData()) {
        loader.start();
        return;
    }

    ResourceRequestInfo info;
    info.url = url.string().utf8().data();
    if (CachedResource* resource = loader.cachedResource())
        info.kind = kindFor(resource->type());

    ResourceResponseData result;
    bool found = provider() && provider()(info, result);
    if (getenv("MARGEN_TRACE"))
        fprintf(stderr, "margen: provider %s kind=%d -> %s (%zu bytes, %s)\n", info.url.c_str(), static_cast<int>(info.kind), found ? "found" : "NOT FOUND", result.data.size(), result.mimeType.c_str());
    if (!found) {
        loader.didFail(ResourceError { "Margen"_s, 404, url, "Resource not found"_s });
        return;
    }

    // result.mimeType is the Content-Type value. A network stack reports it as a response header and WebCore
    // reads it back from there: CachedCSSStyleSheet::responseMIMEType() takes it from the header, so without
    // the header a text/plain stylesheet would pass the strict-mode MIME check (KI-3, content-type-001).
    String contentType = String::fromUTF8(result.mimeType.c_str());
    String mimeType = extractMIMETypeFromMediaType(contentType);
    String charset = extractCharsetFromMediaType(contentType).toString();
    ResourceResponse response(URL(url), String { mimeType.isEmpty() ? contentType : mimeType }, static_cast<long long>(result.data.size()), String { charset });
    response.setHTTPStatusCode(result.status);
    if (!contentType.isEmpty())
        response.setHTTPHeaderField(HTTPHeaderName::ContentType, contentType);
    for (auto& [name, value] : result.headers)
        response.setHTTPHeaderField(String::fromUTF8(name.c_str()), String::fromUTF8(value.c_str()));

    Ref buffer = SharedBuffer::create(std::span<const uint8_t>(result.data.data(), result.data.size()));
    long long size = static_cast<long long>(result.data.size());
    loader.didReceiveResponse(WTF::move(response), [loader = Ref { loader }, buffer = WTF::move(buffer), size]() mutable {
        if (size)
            loader->didReceiveBuffer(buffer.get(), size, DataPayloadWholeResource);
        loader->didFinishLoading(NetworkLoadMetrics { });
    });
}

class MargenLoaderStrategy final : public LoaderStrategy {
public:
    void loadResource(LocalFrame& frame, CachedResource& resource, ResourceRequest&& request, const ResourceLoaderOptions& options, CompletionHandler<void(RefPtr<SubresourceLoader>&&)>&& completionHandler) final
    {
        if (getenv("MARGEN_TRACE"))
            fprintf(stderr, "margen: loadResource %s\n", request.url().string().utf8().data());
        SubresourceLoader::create(frame, resource, WTF::move(request), options, [completionHandler = WTF::move(completionHandler)](RefPtr<SubresourceLoader>&& loader) mutable {
            if (getenv("MARGEN_TRACE"))
                fprintf(stderr, "margen: SubresourceLoader::create -> %s\n", loader ? "loader" : "null");
            if (loader) {
                inFlightLoaders().append(*loader);
                RunLoop::mainSingleton().dispatch([loader = Ref { *loader }] { deliver(loader.get()); });
            }
            completionHandler(WTF::move(loader));
        });
    }

    void loadResourceSynchronously(FrameLoader&, ResourceLoaderIdentifier, const ResourceRequest&, ClientCredentialPolicy, const FetchOptions&, const HTTPHeaderMap&, ResourceError&, ResourceResponse&, Vector<uint8_t>&) final { }
    void pageLoadCompleted(WebCore::Page&) final { }
    void browsingContextRemoved(LocalFrame&) final { }
    void remove(ResourceLoader*) final { }
    void setDefersLoading(ResourceLoader&, bool) final { }
    void crossOriginRedirectReceived(ResourceLoader*, const URL&) final { }
    void servePendingRequests(ResourceLoadPriority) final { }
    void suspendPendingRequests() final { }
    void resumePendingRequests() final { }
    void startPingLoad(LocalFrame&, ResourceRequest&, const HTTPHeaderMap&, const FetchOptions&, ContentSecurityPolicyImposition, PingLoadCompletionHandler&&) final { }
    void preconnectTo(FrameLoader&, ResourceRequest&&, StoredCredentialsPolicy, ShouldPreconnectAsFirstParty, PreconnectCompletionHandler&&) final { }
    void setCaptureExtraNetworkLoadMetricsEnabled(bool) final { }
    bool isOnLine() const final { return true; }
    void addOnlineStateChangeListener(Function<void(bool)>&&) final { }
    void isResourceLoadFinished(CachedResource&, CompletionHandler<void(bool)>&&) final { }

    ResourceError cancelledError(const ResourceRequest&) const final { return { }; }
    ResourceError blockedError(const ResourceRequest&) const final { return { }; }
    bool isBlockedError(const ResourceError&) const final { return false; }
    ResourceError blockedByContentBlockerError(const ResourceRequest&) const final { return { }; }
    ResourceError cannotShowURLError(const ResourceRequest&) const final { return { }; }
    ResourceError interruptedForPolicyChangeError(const ResourceRequest&) const final { return { }; }
    ResourceError cannotShowMIMETypeError(const ResourceResponse&) const final { return { }; }
    ResourceError fileDoesNotExistError(const ResourceResponse&) const final { return { }; }
    ResourceError httpsUpgradeRedirectLoopError(const ResourceRequest&) const final { return { }; }
    ResourceError httpNavigationWithHTTPSOnlyError(const ResourceRequest&) const final { return { }; }
    bool isHttpNavigationWithHTTPSOnlyError(const ResourceError&) const final { return false; }
    ResourceError pluginWillHandleLoadError(const ResourceResponse&) const final { return { }; }
};

} // namespace

bool hasPendingSubresourceLoads()
{
    inFlightLoaders().removeAllMatching([](auto& loader) { return loader->reachedTerminalState(); });
    return !inFlightLoaders().isEmpty();
}

LoaderStrategy* createLoaderStrategy()
{
    return new MargenLoaderStrategy;
}

} // namespace Margen
