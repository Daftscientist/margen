/*
 * Copyright (C) 2000 Lars Knoll (knoll@kde.org)
 *           (C) 2000 Antti Koivisto (koivisto@kde.org)
 *           (C) 2000 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2003-2023 Apple Inc. All rights reserved.
 * Copyright (C) 2026 Samuel Weinig <sam@webkit.org>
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
 *
 */

// The paint half of StyleImageRenderer and RenderImageResource (crates/rendertree): making the drawable image for a style
// image, and whether what it draws covers its box. The bodies are the members' original ones; the tree half keeps the
// loaded state, the sizes, the SVG resource lookup and the client registration.

#include "config.h"
#include "StyleImageRenderer.h"

#include "BitmapImage.h"
#include "CSSImageValue.h"
#include "CachedImage.h"
#include "CachedImageClient.h"
#include "CachedImageRendererInputs.h"
#include "ColorImageGeneratedImage.h"
#include "ContainerNodeInlines.h"
#include "CrossfadeGeneratedImage.h"
#include "Document.h"
#include "DocumentSVG.h"
#include "FloatSize.h"
#include "FloatSizeHash.h"
#include "FrameViewHost.h"
#include "GeneratedImage.h"
#include "GradientImage.h"
#include "NamedImageGeneratedImage.h"
#include "NodeRenderStyle.h"
#include "NullGraphicsContext.h"
#include "ReferencedSVGResources.h"
#include "RenderElement.h"
#include "RenderImage.h"
#include "RenderImageResource.h"
#include "RenderObjectInlines.h"
#include "RenderSVGResourceMasker.h"
#include "RenderView.h"
#include "SVGDocument.h"
#include "SVGMaskElement.h"
#include "SVGResourceImage.h"
#include "SVGSVGElement.h"
#include "SVGURIReference.h"
#include "Settings.h"
#include "StyleBackgroundLayer.h"
#include "StyleCachedImage.h"
#include "StyleColor.h"
#include "StyleColorImage.h"
#include "StyleColorResolver.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleCrossfadeImage.h"
#include "StyleCursorImage.h"
#include "StyleEnvironment.h"
#include "StyleFilter.h"
#include "StyleFilterImage.h"
#include "StyleGeneratedImage.h"
#include "StyleGradient.h"
#include "StyleGradientImage.h"
#include "StyleImage.h"
#include "StyleImageRendererCache.h"
#include "StyleInvalidImage.h"
#include "StyleMaskLayer.h"
#include "StyleMultiImage.h"
#include "StyleNamedImage.h"
#include "StylePaintImage.h"
#include "StylePrimitiveNumeric.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include "StylePrimitiveNumericTypes.h"
#include "Timer.h"
#include <WebCore/G4StyleImageClient.h>

namespace WebCore {

WebCore::GeneratedImage* StyleImageRenderer::cachedImageForSize(const Style::Image& descriptor, FloatSize size)
{
    if (size.isEmpty())
        return nullptr;
    auto* entry = cache(descriptor).images.get(size);
    if (!entry)
        return nullptr;
    entry->timer.restart();
    return entry->image.get();
}

void StyleImageRenderer::saveCachedImageForSize(const Style::Image& descriptor, FloatSize size, WebCore::GeneratedImage& image)
{
    auto& attachment = cache(descriptor);
    ASSERT(!attachment.images.contains(size));
    attachment.images.add(size, makeUnique<Cache::Entry>(attachment, size, StageOwnedPtr<GeneratedImage> { Ref { image } }));
}

RefPtr<WebCore::Image> StyleImageRenderer::image(const Style::CachedImage& descriptor, const RenderElement* renderer, const FloatSize&, const GraphicsContext&, bool)
{
    ASSERT(!descriptor.m_isPending);

    if (CheckedPtr renderSVGResource = StyleImageRenderer::renderSVGResource(descriptor, renderer))
        return SVGResourceImage::create(*renderSVGResource, descriptor.m_url);

    if (auto renderSVGResource = legacyRenderSVGResource(descriptor, renderer))
        return SVGResourceImage::create(*renderSVGResource, descriptor.m_url);

    if (!descriptor.m_cachedImage)
        return nullptr;

    return protect(descriptor.m_cachedImage)->imageForRenderer(renderer);
}

bool StyleImageRenderer::knownToBeOpaque(const Style::CachedImage& descriptor, const RenderElement& renderer)
{
    if (!descriptor.m_cachedImage)
        return false;
    RefPtr image = protect(descriptor.m_cachedImage)->imageForRenderer(&renderer);
    return image && image->currentFrameKnownToBeOpaque();
}

bool StyleImageRenderer::knownToBeOpaque(const Style::CrossfadeImage& descriptor, const RenderElement& renderer)
{
    if (descriptor.m_from && !StyleImageRenderer(*protect(descriptor.m_from)).knownToBeOpaque(renderer))
        return false;
    if (descriptor.m_to && !StyleImageRenderer(*protect(descriptor.m_to)).knownToBeOpaque(renderer))
        return false;
    return true;
}

RefPtr<WebCore::Image> StyleImageRenderer::image(const Style::InvalidImage&, const RenderElement*, const FloatSize&, const GraphicsContext&, bool)
{
    return &WebCore::Image::nullImage();
}

RefPtr<WebCore::Image> StyleImageRenderer::image(const Style::ColorImage& descriptor, const RenderElement* renderer, const FloatSize& size, const GraphicsContext&, bool)
{
    if (!renderer)
        return &WebCore::Image::nullImage();

    if (size.isEmpty())
        return nullptr;

    auto inputs = inputsForRenderer(renderer);
    auto color = Style::ColorResolver { *inputs.style }.colorResolvingCurrentColor(descriptor.m_color);
    return ColorImageGeneratedImage::create(color, size);
}

bool StyleImageRenderer::knownToBeOpaque(const Style::ColorImage& descriptor, const RenderElement& renderer)
{
    return Style::ColorResolver { renderer.style() }.colorResolvingCurrentColor(descriptor.m_color).isOpaque();
}

RefPtr<WebCore::Image> StyleImageRenderer::image(const Style::PaintImage&, const RenderElement* renderer, const FloatSize& size, const GraphicsContext&, bool)
{
    if (!renderer)
        return &WebCore::Image::nullImage();

    if (size.isEmpty())
        return nullptr;

    // paint() needs a paint worklet, and worklets went with JavaScript (PROJECT.md 4.2): nothing is drawn.
    return nullptr;
}

bool StyleImageRenderer::knownToBeOpaque(const Style::PaintImage&, const RenderElement&)
{
    return false;
}

RefPtr<WebCore::Image> StyleImageRenderer::image(const Style::NamedImage& descriptor, const RenderElement* renderer, const FloatSize& size, const GraphicsContext&, bool)
{
    if (!renderer)
        return &WebCore::Image::nullImage();

    if (size.isEmpty())
        return nullptr;

    return NamedImageGeneratedImage::create(descriptor.m_name.value, size);
}

bool StyleImageRenderer::knownToBeOpaque(const Style::NamedImage&, const RenderElement&)
{
    return false;
}

bool StyleImageRenderer::knownToBeOpaque(const Style::FilterImage&, const RenderElement&)
{
    return false;
}

RefPtr<WebCore::Image> StyleImageRenderer::image(const Style::GradientImage& descriptor, const RenderElement* renderer, const FloatSize& size, const GraphicsContext&, bool isForFirstLine)
{
    if (!renderer)
        return &WebCore::Image::nullImage();

    if (size.isEmpty())
        return nullptr;

    auto inputs = inputsForRenderer(renderer);
    CheckedRef style = isForFirstLine ? *inputs.firstLineStyle : *inputs.style;

    bool cacheable = descriptor.m_knownCacheableBarringFilter && style->appleColorFilter().isNone();
    if (cacheable) {
        if (auto* result = cachedImageForSize(descriptor, size))
            return result;
    }

    auto gradient = Style::createPlatformGradient(descriptor.m_gradient, size, style);

    auto newImage = WebCore::GradientImage::create(WTF::move(gradient), size);
    if (cacheable)
        saveCachedImageForSize(descriptor, size, newImage);
    return newImage;
}

bool StyleImageRenderer::knownToBeOpaque(const Style::GradientImage& descriptor, const RenderElement& renderer)
{
    return Style::isOpaque(descriptor.m_gradient, renderer.style());
}

bool StyleImageRenderer::knownToBeOpaque(const RenderElement& renderer) const
{
    RefPtr<const Style::Image> selected = m_descriptor.selectedImage();
    if (!selected)
        return { };
    if (auto* descriptor = dynamicDowncast<Style::CachedImage>(*selected))
        return knownToBeOpaque(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::CrossfadeImage>(*selected))
        return knownToBeOpaque(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::FilterImage>(*selected))
        return knownToBeOpaque(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::GradientImage>(*selected))
        return knownToBeOpaque(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::ColorImage>(*selected))
        return knownToBeOpaque(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::NamedImage>(*selected))
        return knownToBeOpaque(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::PaintImage>(*selected))
        return knownToBeOpaque(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::InvalidImage>(*selected))
        return knownToBeOpaque(*descriptor, renderer);
    RELEASE_ASSERT_NOT_REACHED();
}

RefPtr<WebCore::Image> StyleImageRenderer::image(const RenderElement* renderer, const FloatSize& size, const GraphicsContext& context, bool firstLine) const
{
    RefPtr<const Style::Image> selected = m_descriptor.selectedImage();
    if (!selected)
        return { };
    if (auto* descriptor = dynamicDowncast<Style::CachedImage>(*selected))
        return image(*descriptor, renderer, size, context, firstLine);
    if (auto* descriptor = dynamicDowncast<Style::CrossfadeImage>(*selected))
        return image(*descriptor, renderer, size, context, firstLine);
    if (auto* descriptor = dynamicDowncast<Style::FilterImage>(*selected))
        return image(*descriptor, renderer, size, context, firstLine);
    if (auto* descriptor = dynamicDowncast<Style::GradientImage>(*selected))
        return image(*descriptor, renderer, size, context, firstLine);
    if (auto* descriptor = dynamicDowncast<Style::ColorImage>(*selected))
        return image(*descriptor, renderer, size, context, firstLine);
    if (auto* descriptor = dynamicDowncast<Style::NamedImage>(*selected))
        return image(*descriptor, renderer, size, context, firstLine);
    if (auto* descriptor = dynamicDowncast<Style::PaintImage>(*selected))
        return image(*descriptor, renderer, size, context, firstLine);
    if (auto* descriptor = dynamicDowncast<Style::InvalidImage>(*selected))
        return image(*descriptor, renderer, size, context, firstLine);
    RELEASE_ASSERT_NOT_REACHED();
}

bool StyleImageRenderer::knownToBeOpaque(const CSSImageValue& value, const RenderElement& renderer)
{
    if (!value.loadRequested())
        return false;
    RefPtr cacheImage = value.cachedImage();
    if (!cacheImage)
        return false;
    RefPtr image = cacheImage->imageForRenderer(&renderer);
    return image && image->currentFrameKnownToBeOpaque();
}

bool StyleImageRenderer::hasOpaqueImage(const Style::BackgroundLayer& layer, const RenderElement& renderer)
{
    RefPtr image = layer.image().tryStyleImage();
    if (!image)
        return false;

    if (layer.composite() == CompositeOperator::Clear
        || layer.composite() == CompositeOperator::Copy)
        return true;

    return layer.blendMode() == BlendMode::Normal
        && layer.composite() == CompositeOperator::SourceOver
        && StyleImageRenderer(*image).knownToBeOpaque(renderer);
}

bool StyleImageRenderer::hasOpaqueImage(const Style::MaskLayer& layer, const RenderElement& renderer)
{
    RefPtr image = layer.image().tryStyleImage();
    if (!image)
        return false;

    if (layer.composite() == CompositeOperator::Clear
        || layer.composite() == CompositeOperator::Copy)
        return true;

    return layer.blendMode() == BlendMode::Normal
        && layer.composite() == CompositeOperator::SourceOver
        && StyleImageRenderer(*image).knownToBeOpaque(renderer);
}

Ref<Image> RenderImageResource::image(const IntSize& size) const
{
    // Generated content may trigger calls to image() while we're still pending, don't assert but gracefully exit.
    if (!m_styleImage)
        return Image::nullImage();

    Ref styleImage = *m_styleImage;
    if (styleImage->isPending())
        return Image::nullImage();

    RefPtr image = StyleImageRenderer(styleImage.get()).image(m_renderer.get(), size, NullGraphicsContext());
    if (!image)
        return Image::nullImage();

    return image.releaseNonNull();
}

} // namespace WebCore
