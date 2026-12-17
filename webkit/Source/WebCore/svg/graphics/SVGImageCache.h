/*
 * Copyright (C) 2011 Research In Motion Limited. All rights reserved.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#pragma once

#include <WebCore/FloatSize.h>
#include <WebCore/Image.h>
#include <WebCore/SVGImageCacheHandle.h>
#include <wtf/HashMap.h>
#include <wtf/RefPtr.h>
#include <wtf/TZoneMalloc.h>

namespace WebCore {

class CachedImage;
class CachedImageClient;
class ImageBuffer;
class LayoutSize;
class RenderObject;

// The SVG layer's partial implementation of the resource family's SVGImageCacheHandle (G2 L, PR #58 M1). It keeps the
// per-client container images and knows nothing of SVGImage or page/: resolvedIntrinsicSize stays pure virtual and the
// page runtime's factory builds the subclass that implements it (SVGImageCacheForSVGImage in page/svgimage/SVGImage.cpp).
class SVGImageCache : public SVGImageCacheHandle {
    WTF_MAKE_TZONE_ALLOCATED_EXPORT(SVGImageCache, WEBCORE_EXPORT);
public:
    explicit SVGImageCache(Image*);
    ~SVGImageCache();

    void removeClientFromCache(const CachedImageClient*) final;

    void setContainerContextForClient(const CachedImageClient&, const LayoutSize&, float, const URL&) final;
    FloatSize imageSizeForClient(const CachedImageClient*) const final;

    Image* imageForRenderer(const RenderObject*) const final;

protected:
    Image* svgImage() const { return m_svgImage.get(); }

private:
    Image* findImageForClient(const CachedImageClient*) const;
    Image* findImageForRenderer(const RenderObject*) const;

    using ImageForContainerMap = HashMap<const CachedImageClient*, Ref<Image>>;

    WeakPtr<Image> m_svgImage;
    ImageForContainerMap m_imageForContainerMap;
};

} // namespace WebCore
