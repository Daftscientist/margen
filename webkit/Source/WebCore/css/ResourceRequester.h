// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <memory>
#include <optional>
#include <wtf/Forward.h>
#include <wtf/OptionSet.h>
#include <wtf/AbstractRefCountedAndCanMakeWeakPtr.h>
#include <wtf/AbstractThreadSafeRefCountedAndCanMakeWeakPtr.h>
#include <wtf/CheckedPtr.h>
#include <wtf/Function.h>
#include <wtf/MonotonicTime.h>
#include <wtf/ReducedResolutionSeconds.h>
#include <wtf/Seconds.h>
#include <WebCore/CachedResourceType.h>
#include <WebCore/ClearPreloadsMode.h>
#include <WebCore/ImageLoadingTypes.h>
#include <WebCore/ResourceErrorOr.h>

namespace WebCore {


template<typename> class CachedResourceHandle;
class ResourceResponse; class SharedBuffer;
class CachedCSSStyleSheet; class CachedFont; class CachedImage; class CachedResource;
class CachedResourceRequest; class CachedSVGDocument; class CachedXSLStyleSheet; class Document;
struct ResourceLoaderOptions;

class ResourceRequester : public AbstractRefCountedAndCanMakeWeakPtr<ResourceRequester> {
public:
    virtual ~ResourceRequester() = default;
    virtual bool isCachedResourceLoader() const = 0;

    virtual ResourceErrorOr<RefPtr<CachedImage>> requestImage(CachedResourceRequest&&, ImageLoading = ImageLoading::Immediate) = 0;
    virtual ResourceErrorOr<Ref<CachedCSSStyleSheet>> requestCSSStyleSheet(CachedResourceRequest&&) = 0;
    virtual CachedResourceHandle<CachedCSSStyleSheet> requestUserCSSStyleSheet(CachedResourceRequest&&) = 0; // impl passes its own Page
    virtual ResourceErrorOr<Ref<CachedFont>> requestFont(CachedResourceRequest&&, bool isSVG) = 0;
    virtual ResourceErrorOr<Ref<CachedSVGDocument>> requestSVGDocument(CachedResourceRequest&&) = 0;
#if ENABLE(XSLT)
    virtual ResourceErrorOr<Ref<CachedXSLStyleSheet>> requestXSLStyleSheet(CachedResourceRequest&&) = 0;
#endif
    virtual ResourceErrorOr<Ref<CachedResource>> requestLinkResource(CachedResourceType, CachedResourceRequest&&) = 0;

    virtual ResourceErrorOr<Ref<CachedResource>> preload(CachedResourceType, CachedResourceRequest&&) = 0;
    virtual RefPtr<CachedImage> createManuallyLoadedImage(CachedResourceRequest&&, Document&) = 0;

    virtual void printAccessDeniedMessage(const URL&) const = 0;
    virtual bool loadXMLExternalEntity(const URL&, ResourceResponse&, RefPtr<SharedBuffer>&) = 0;
    virtual CachedResource* cachedResource(const URL&) const = 0;
    virtual bool imagesEnabled() const = 0;
    virtual bool autoLoadImages() const = 0;
    virtual bool shouldDeferImageLoad(const URL&) const = 0;
    virtual void incrementRequestCount(const CachedResource&) = 0;
    virtual void decrementRequestCount(const CachedResource&) = 0;
    virtual void notifyFinished(const CachedResource&) = 0;
    virtual void clearPreloads(ClearPreloadsMode) = 0;
    virtual void stopUnusedPreloadsTimer() = 0;
    virtual void documentDidFinishLoadEvent() = 0;
    virtual void beginLoadFont(CachedFont&) = 0;
    virtual void fontLoadDone() = 0;
    virtual Document* document() const = 0;
    virtual void setDocument(Document*) = 0;   // XMLDocumentParserScope swaps the loader's document

    // Replaces CachedResourceLoader::defaultCachedResourceOptions(); defined in css/ResourceRequester.cpp.
    static const ResourceLoaderOptions& defaultOptions();
    virtual void suspendPendingRequests() = 0;
    virtual void resumePendingRequests() = 0;
};

} // namespace WebCore
