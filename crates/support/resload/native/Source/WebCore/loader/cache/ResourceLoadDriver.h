// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/CachedResourceType.h>
#include <WebCore/ResourceLoaderOptions.h>
#include <wtf/CompletionHandler.h>
#include <wtf/Forward.h>
#include <wtf/Function.h>
#include <wtf/RefCounted.h>
#include <wtf/RefPtr.h>

namespace WebCore {

class CachedResource;
enum class CachePolicy : uint8_t;
class HTTPHeaderMap;
class KeepaliveRequestTracker;
class ResourceError;
class ResourceLoadHandle;
class ResourceRequest;
class ResourceResponse;
class Settings;

// Identity of the scope (the document) that a load was started for. CachedImage compares scopes to decide whether a
// load may skip revalidation (https://html.spec.whatwg.org/#ignore-higher-layer-caching). The driver hands out one token
// per document, and a token is never reused for another one, so a resource that outlives its document never matches.
class ResourceLoadScope final : public RefCounted<ResourceLoadScope> {
public:
    static Ref<ResourceLoadScope> create() { return adoptRef(*new ResourceLoadScope); }

private:
    ResourceLoadScope() = default;
};

// The settings of the page a load was started for, as resource loading holds them: kept alive, never read. CachedImage
// keeps them for the image layer, which passes them on through ImageObserver::settings() (an SVG image copies a few of
// them into its own page). Settings is defined above this crate, so the driver wraps them in this handle.
class ResourceSettingsHandle : public RefCounted<ResourceSettingsHandle> {
public:
    virtual ~ResourceSettingsHandle() = default;
    virtual const Settings& settings() const = 0;

protected:
    ResourceSettingsHandle() = default;
};

// G2 L (decision O2): the loading runtime as the resource family sees it. CachedResource::load, CachedImage::load and
// CachedResource::canSkipRevalidation ask the driver for everything that depends on the frame, the document, the page
// or the loader strategy, so resload reaches none of FrameLoader, DocumentLoader, CachedResourceLoader, ResourceLoader,
// SubresourceLoader, LoaderStrategy, PlatformStrategies or LocalFrame. CachedResourceLoader implements it.
class ResourceLoadDriver {
public:
    // Decides whether a load of this resource may start now. The driver checks, in this order, that the loader has a
    // frame, that neither the top document nor the document is in (or entering) the back/forward cache, and, when
    // securityCheck is set, that the frame is not provisional and has an active document loader that is not stopping.
    // It logs the reason (the CachedResource::load release-log lines, with the resource as the pointer). False means
    // CachedResource::failBeforeStarting().
    //   isBeaconOrPing: options.keepAlive || shouldUsePingLoad(type), which may go through during pagehide and skips the
    //   security-state check.
    virtual bool mayStartLoad(const CachedResource&, bool isBeaconOrPing, bool securityCheck) = 0;

    virtual CachePolicy cachePolicy(CachedResourceType, const URL&) const = 0;
    // FrameLoader::updateRequestAndAddExtraFields(request, IsMainResource::No, FrameLoadType::Standard, ShouldUpdateAppInitiatedValue::Yes).
    virtual void addExtraRequestFields(ResourceRequest&) = 0;
    virtual KeepaliveRequestTracker& keepaliveRequestTracker() = 0;

    // The loader strategy's ping path (deprecated) and its resource load. The completion handlers run as the strategy's do;
    // the load completion receives the loader (null when it could not be created, after the driver logged that).
    virtual bool usePingLoad() const = 0;
    virtual void startPingLoad(ResourceRequest&, const HTTPHeaderMap& originalHeaders, const ResourceLoaderOptions&, ContentSecurityPolicyImposition, Function<void(const ResourceError&, const ResourceResponse&)>&&) = 0;
    virtual void startResourceLoad(CachedResource&, ResourceRequest&&, const ResourceLoaderOptions&, CompletionHandler<void(RefPtr<ResourceLoadHandle>&&)>&&) = 0;

    // CachedImage.
    virtual bool shouldPerformImageLoad(const URL&) const = 0;
    virtual RefPtr<ResourceLoadScope> loadScope() const = 0;
    // The settings of the page this driver loads for; null without a page.
    virtual RefPtr<const ResourceSettingsHandle> settingsHandle() const = 0;

protected:
    ~ResourceLoadDriver() = default;
};

} // namespace WebCore
