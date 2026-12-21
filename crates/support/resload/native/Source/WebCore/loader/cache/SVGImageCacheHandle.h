// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/FloatSize.h>
#include <memory>
#include <wtf/Forward.h>
#include <wtf/URL.h>

namespace WebCore {

class CachedImageClient;
class Image;
class LayoutSize;
class RenderObject;

// G2 L (decision O2): the per-client container-size cache of an SVG image, as CachedImage uses it. The SVG layer
// implements it (SVGImageCache) and registers its factory with the runtime (PageRuntimeServicesProvider, next to
// Image::setSVGImageCreator), so CachedImage never constructs or calls the SVG classes.
class SVGImageCacheHandle {
public:
    virtual ~SVGImageCacheHandle() = default;

    virtual void removeClientFromCache(const CachedImageClient*) = 0;
    virtual void setContainerContextForClient(const CachedImageClient&, const LayoutSize&, float, const URL&) = 0;
    // The size of the image laid out for this client's container, or of the SVG image itself for a null client or one
    // without a container.
    virtual FloatSize imageSizeForClient(const CachedImageClient*) const = 0;
    virtual Image* imageForRenderer(const RenderObject*) const = 0;
    // SVGImage::resolvedIntrinsicSize(density) of the cached SVG image.
    virtual FloatSize resolvedIntrinsicSize(float density) const = 0;

    using Factory = std::unique_ptr<SVGImageCacheHandle> (*)(Image&);
    WEBCORE_EXPORT static void setFactory(Factory);
    // The cache for an SVG image. Null when no factory is registered.
    static std::unique_ptr<SVGImageCacheHandle> create(Image&);
};

} // namespace WebCore
