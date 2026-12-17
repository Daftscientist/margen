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

#include "config.h"
#include "FloatSizeHash.h"
#include <wtf/HashMap.h>
#include "StyleMaskLayer.h"
#include "StyleBackgroundLayer.h"
#include "AnimationUtilities.h"
#include "BitmapImage.h"
#include "CSSColorImageValue.h"
#include "CSSCrossfadeValue.h"
#include "CSSCursorImageValue.h"
#include "CSSFilterImageValue.h"
#include "CSSFilterRenderer.h"
#include "CSSGradientValue.h"
#include "CSSImageSetOptionValue.h"
#include "CSSImageSetValue.h"
#include "CSSImageValue.h"
#include "CSSNamedImageValue.h"
#include "CSSPaintImageValue.h"
#include "CSSPrimitiveValue.h"
#include "CSSValuePair.h"
#include "CSSValuePool.h"
#include "CSSVariableData.h"
#include "CachedImage.h"
#include "CachedImageRendererInputs.h"
#include "CachedImageClient.h"
#include "CachedResourceHandle.h"
#include "CachedResourceSlot.h"
#include "ColorImageGeneratedImage.h"
#include "ContainerNodeInlines.h"
#include "CrossfadeGeneratedImage.h"
#include "DeprecatedCSSOMPrimitiveValue.h"
#include "DeprecatedCSSOMValue.h"
#include "Document.h"
#include "DocumentSVG.h"
#include "FloatSize.h"
#include "FrameViewHost.h"
#include <WebCore/G4StyleImageClient.h>
#include "GeneratedImage.h"
#include "GradientImage.h"
#include "HostWindow.h"
#include "ImageBuffer.h"
#include "MIMETypeRegistry.h"
#include "NamedImageGeneratedImage.h"
#include "NodeRenderStyle.h"
#include "NullGraphicsContext.h"
#include "ReferencedSVGResources.h"
#include "RenderElement.h"
#include "RenderImage.h"
#include "RenderObjectInlines.h"
#include "RenderSVGResourceMasker.h"
#include "RenderView.h"
#include "ResourceRequester.h"
#include "SVGDocument.h"
#include "SVGMaskElement.h"
#include "SVGResourceImage.h"
#include "SVGSVGElement.h"
#include "SVGURIReference.h"
#include "Settings.h"
#include "StyleBuilderState.h"
#include "StyleCachedImage.h"
#include "StyleColor.h"
#include "StyleColorImage.h"
#include "StyleColorResolver.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleCrossfadeImage.h"
#include "StyleCursorImage.h"
#include "StyleCustomIdent.h"
#include "StyleEnvironment.h"
#include "StyleFilter.h"
#include "StyleFilterImage.h"
#include "StyleGeneratedImage.h"
#include "StyleGradient.h"
#include "StyleGradientImage.h"
#include "StyleImage.h"
#include "StyleImageCreation.h"
#include "StyleImageRenderer.h"
#include "StyleImageSet.h"
#include "StyleInvalidImage.h"
#include "StyleMultiImage.h"
#include "StyleNamedImage.h"
#include "StylePaintImage.h"
#include "StylePrimitiveNumeric.h"
#include "StylePrimitiveNumericTypes+Blending.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include "StylePrimitiveNumericTypes.h"
#include "StyleString.h"
#include "Timer.h"
namespace WebCore::StyleCompose {


Style::StyleImageInputs StyleImageRenderer::inputsForRenderer(const RenderElement* renderer)
{
    Style::StyleImageInputs inputs;
    if (!renderer)
        return inputs;
    inputs.style = &renderer->style();
    inputs.firstLineStyle = &renderer->firstLineStyle();
    inputs.currentColor = renderer->style().color();
    inputs.scaleFactor = renderer->document().deviceScaleFactor();
    return inputs;
}

Style::StyleImageClientIdentifier StyleImageRenderer::clientIdentifierForRenderer(const RenderElement& renderer)
{
    // The renderer client is created on first use. Paint and layout realization never asks for it.
    return renderer.styleImageClient().identifier();
}

struct StyleImageRenderer::Cache final : Style::StyleImageAttachment {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(Cache);
public:
    explicit Cache(const Style::Image& descriptor) : descriptor(descriptor) { }
    const Style::Image& descriptor;
    struct Entry {
        WTF_DEPRECATED_MAKE_FAST_ALLOCATED(Entry);
    public:
        Entry(Cache& owner, FloatSize size, WebCore::GeneratedImage& image)
            : image(image), timer([&owner, size] { Ref protectedDescriptor = owner.descriptor; owner.images.remove(size); }, 3_s) { timer.restart(); }
        Ref<WebCore::GeneratedImage> image;
        DeferrableOneShotTimer timer;
    };
    std::optional<bool> isRenderSVGResource;
    FloatSize containerSize;
    HashMap<FloatSize, std::unique_ptr<Entry>> images;
};
StyleImageRenderer::Cache* StyleImageRenderer::existingCache(const Style::Image& descriptor)
{
    return static_cast<Cache*>(descriptor.attachment());
}
StyleImageRenderer::Cache& StyleImageRenderer::cache(const Style::Image& descriptor)
{
    if (!descriptor.attachment())
        descriptor.setAttachment(makeUnique<Cache>(descriptor));
    return static_cast<Cache&>(*descriptor.attachment());
}
WebCore::GeneratedImage* StyleImageRenderer::cachedImageForSize(const Style::Image& descriptor, FloatSize size)
{
    if (size.isEmpty())
        return nullptr;
    auto* entry = cache(descriptor).images.get(size);
    if (!entry)
        return nullptr;
    entry->timer.restart();
    return entry->image.ptr();
}
void StyleImageRenderer::saveCachedImageForSize(const Style::Image& descriptor, FloatSize size, WebCore::GeneratedImage& image)
{
    auto& attachment = cache(descriptor);
    ASSERT(!attachment.images.contains(size));
    attachment.images.add(size, makeUnique<Cache::Entry>(attachment, size, image));
}
void StyleImageRenderer::setContainerContextForRenderer(const Style::GeneratedImage& descriptor, const RenderElement&, const FloatSize& size, float, const WTF::URL&)
{
    cache(descriptor).containerSize = size;
}
void StyleImageRenderer::setContainerContextForRenderer(const Style::CursorImage& descriptor, const RenderElement& renderer, const FloatSize& containerSize, float containerZoom, const WTF::URL& url)
{
    if (!descriptor.hasCachedImage())
        return;
    protect(descriptor.cachedImage())->setContainerContextForClient(renderer.cachedImageClient(), LayoutSize(containerSize), containerZoom, !url.isNull() ? url : descriptor.m_originalURL.resolved);
}

FloatSize StyleImageRenderer::fixedSize(const RenderElement& renderer) const
{
    if (auto* descriptor = dynamicDowncast<Style::CrossfadeImage>(m_descriptor))
        return fixedSize(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::FilterImage>(m_descriptor))
        return fixedSize(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::GradientImage>(m_descriptor))
        return fixedSize(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::ColorImage>(m_descriptor))
        return fixedSize(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::NamedImage>(m_descriptor))
        return fixedSize(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::PaintImage>(m_descriptor))
        return fixedSize(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::InvalidImage>(m_descriptor))
        return fixedSize(*descriptor, renderer);
    RELEASE_ASSERT_NOT_REACHED();
}

FloatSize StyleImageRenderer::imageSize(const Style::GeneratedImage& descriptor, const RenderElement* renderer, float multiplier, ImageSizeType)
{
    if (!descriptor.m_fixedSize)
        return cache(descriptor).containerSize;

    if (!renderer)
        return { };

    FloatSize fixedSize = StyleImageRenderer(descriptor).fixedSize(*renderer);
    if (multiplier == 1.0f)
        return fixedSize;

    float width = fixedSize.width() * multiplier;
    float height = fixedSize.height() * multiplier;

    // Don't let images that have a width/height >= 1 shrink below 1 device pixel when zoomed.
    float deviceScaleFactor = protect(renderer->document())->deviceScaleFactor();
    if (fixedSize.width() > 0)
        width = std::max<float>(1 / deviceScaleFactor, width);
    if (fixedSize.height() > 0)
        height = std::max<float>(1 / deviceScaleFactor, height);

    return { width, height };
}

void StyleImageRenderer::computeIntrinsicDimensions(const Style::GeneratedImage& descriptor, const RenderElement* renderer, float& intrinsicWidth, float& intrinsicHeight, FloatSize& intrinsicRatio)
{
    // At a zoom level of 1 the image is guaranteed to have a device pixel size.
    FloatSize size = floorSizeToDevicePixels(LayoutSize(imageSize(descriptor, renderer, 1, ImageSizeType::UsedSize)), renderer ? protect(renderer->document())->deviceScaleFactor() : 1);
    intrinsicWidth = size.width();
    intrinsicHeight = size.height();
    intrinsicRatio = size;
}

LegacyRenderSVGResourceContainer* StyleImageRenderer::uncheckedRenderSVGResource(const Style::CachedImage& descriptor, TreeScope& treeScope, const AtomString& fragment)
{
    auto renderSVGResource = ReferencedSVGResources::referencedRenderResource(treeScope, fragment);
    cache(descriptor).isRenderSVGResource = renderSVGResource != nullptr;
    return renderSVGResource;
}

LegacyRenderSVGResourceContainer* StyleImageRenderer::uncheckedRenderSVGResource(const Style::CachedImage& descriptor, const RenderElement* renderer)
{
    if (!renderer)
        return nullptr;

    // Without a fragment the URL can never name an SVG resource, and both lookups answer null before they read the remembered result.
    if (!descriptor.m_url.resolved.string().contains('#'))
        return nullptr;

    if (!descriptor.m_cachedImage) {
        auto fragmentIdentifier = SVGURIReference::fragmentIdentifierFromIRIString(descriptor.m_url, protect(renderer->document()));
        return uncheckedRenderSVGResource(descriptor, protect(renderer->treeScopeForSVGReferences()), fragmentIdentifier);
    }

    RefPtr image = protect(descriptor.m_cachedImage)->image();
    if (!image)
        return nullptr;

    RefPtr svgDocument = image->svgDocument();
    auto rootElement = svgDocument ? DocumentSVG::rootElement(*svgDocument) : nullptr;
    if (!rootElement)
        return nullptr;

    return uncheckedRenderSVGResource(descriptor, protect(rootElement->treeScopeForSVGReferences()), descriptor.m_url.resolved.fragmentIdentifier().toAtomString());
}

LegacyRenderSVGResourceContainer* StyleImageRenderer::legacyRenderSVGResource(const Style::CachedImage& descriptor, const RenderElement* renderer)
{
    if (auto* remembered = existingCache(descriptor); remembered && remembered->isRenderSVGResource && !*remembered->isRenderSVGResource)
        return nullptr;
    return uncheckedRenderSVGResource(descriptor, renderer);
}

RenderSVGResourceContainer* StyleImageRenderer::renderSVGResource(const Style::CachedImage& descriptor, const RenderElement* renderer)
{
    if (auto* remembered = existingCache(descriptor); remembered && remembered->isRenderSVGResource)
        return nullptr;

    if (!renderer)
        return nullptr;

    if (!descriptor.m_url.resolved.string().contains('#'))
        return nullptr;

    if (!descriptor.m_cachedImage) {
        if (RefPtr referencedMaskElement = ReferencedSVGResources::referencedMaskElement(protect(renderer->treeScopeForSVGReferences()), descriptor)) {
            if (auto* referencedMaskerRenderer = dynamicDowncast<RenderSVGResourceMasker>(referencedMaskElement->renderer()))
                return referencedMaskerRenderer;
        }
        return nullptr;
    }

    RefPtr image = protect(descriptor.m_cachedImage)->image();
    if (!image)
        return nullptr;

    RefPtr svgDocument = image->svgDocument();
    auto rootElement = svgDocument ? DocumentSVG::rootElement(*svgDocument) : nullptr;
    if (!rootElement)
        return nullptr;

    auto referencedMaskElement = ReferencedSVGResources::referencedMaskElement(protect(rootElement->treeScopeForSVGReferences()), descriptor.m_url.resolved.fragmentIdentifier().toAtomString());
    if (!referencedMaskElement)
        return nullptr;

    return dynamicDowncast<RenderSVGResourceMasker>(referencedMaskElement->renderer());
}

bool StyleImageRenderer::isRenderSVGResource(const Style::CachedImage& descriptor, const RenderElement* renderer)
{
    return renderSVGResource(descriptor, renderer) || legacyRenderSVGResource(descriptor, renderer);
}

bool StyleImageRenderer::canRender(const Style::CachedImage& descriptor, const RenderElement* renderer, float multiplier)
{
    if (isRenderSVGResource(descriptor, renderer))
        return true;
    if (!descriptor.m_cachedImage)
        return false;
    return protect(descriptor.m_cachedImage)->canRender(cachedImageRendererInputs(renderer), multiplier);
}

bool StyleImageRenderer::isLoaded(const Style::CachedImage& descriptor, const RenderElement* renderer)
{
    if (isRenderSVGResource(descriptor, renderer))
        return true;
    if (!descriptor.m_cachedImage)
        return false;
    return descriptor.m_cachedImage->isLoaded();
}

FloatSize StyleImageRenderer::imageSize(const Style::CachedImage& descriptor, const RenderElement* renderer, float multiplier, ImageSizeType sizeType)
{
    if (isRenderSVGResource(descriptor, renderer))
        return cache(descriptor).containerSize;
    if (!descriptor.m_cachedImage)
        return { };
    float density = 1.0f;
    if (CheckedPtr renderImage = dynamicDowncast<RenderImage>(renderer))
        density = renderImage->imageDevicePixelRatio();
    return protect(descriptor.m_cachedImage)->imageSize(cachedImageRendererInputs(renderer), multiplier, sizeType, density) / descriptor.m_scaleFactor;
}

void StyleImageRenderer::computeIntrinsicDimensions(const Style::CachedImage& descriptor, const RenderElement* renderer, float& intrinsicWidth, float& intrinsicHeight, FloatSize& intrinsicRatio)
{
    // In case of an SVG resource, we should return the container size.
    if (isRenderSVGResource(descriptor, renderer)) {
        FloatSize size = floorSizeToDevicePixels(LayoutSize(cache(descriptor).containerSize), renderer ? protect(renderer->document())->deviceScaleFactor() : 1);
        intrinsicWidth = size.width();
        intrinsicHeight = size.height();
        intrinsicRatio = size;
        return;
    }

    if (!descriptor.m_cachedImage)
        return;

    descriptor.intrinsicDimensions(intrinsicWidth, intrinsicHeight, intrinsicRatio);
}

void StyleImageRenderer::setContainerContextForRenderer(const Style::CachedImage& descriptor, const RenderElement& renderer, const FloatSize& containerSize, float containerZoom, const WTF::URL& url)
{
    cache(descriptor).containerSize = containerSize;
    if (!descriptor.m_cachedImage)
        return;
    protect(descriptor.m_cachedImage)->setContainerContextForClient(protect(renderer.cachedImageClient()), LayoutSize(containerSize), containerZoom, !url.isNull() ? url : descriptor.m_url.resolved);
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

bool StyleImageRenderer::currentFrameIsComplete(const Style::CachedImage& descriptor, const RenderElement* renderer)
{
    if (!descriptor.m_cachedImage)
        return false;
    RefPtr image = protect(descriptor.m_cachedImage)->imageForRenderer(renderer);
    return image && image->currentFrameIsComplete();
}

bool StyleImageRenderer::knownToBeOpaque(const Style::CachedImage& descriptor, const RenderElement& renderer)
{
    if (!descriptor.m_cachedImage)
        return false;
    RefPtr image = protect(descriptor.m_cachedImage)->imageForRenderer(&renderer);
    return image && image->currentFrameKnownToBeOpaque();
}


bool StyleImageRenderer::currentFrameIsComplete(const Style::CrossfadeImage& descriptor, const RenderElement* renderer)
{
    if (descriptor.m_from && !StyleImageRenderer(*protect(descriptor.m_from)).currentFrameIsComplete(renderer))
        return false;
    if (descriptor.m_to && !StyleImageRenderer(*protect(descriptor.m_to)).currentFrameIsComplete(renderer))
        return false;
    return true;
}

bool StyleImageRenderer::knownToBeOpaque(const Style::CrossfadeImage& descriptor, const RenderElement& renderer)
{
    if (descriptor.m_from && !StyleImageRenderer(*protect(descriptor.m_from)).knownToBeOpaque(renderer))
        return false;
    if (descriptor.m_to && !StyleImageRenderer(*protect(descriptor.m_to)).knownToBeOpaque(renderer))
        return false;
    return true;
}

FloatSize StyleImageRenderer::fixedSize(const Style::CrossfadeImage& descriptor, const RenderElement& renderer)
{
    if (!descriptor.m_from || !descriptor.m_to)
        return { };

    auto fromImageSize = StyleImageRenderer(*protect(descriptor.m_from)).imageSize(&renderer, 1);
    auto toImageSize = StyleImageRenderer(*protect(descriptor.m_to)).imageSize(&renderer, 1);

    // Rounding issues can cause transitions between images of equal size to return
    // a different fixed size; avoid performing the interpolation if the images are the same size.
    if (fromImageSize == toImageSize)
        return fromImageSize;

    float progress = descriptor.m_progress.value.value;
    float inverseProgress = 1 - progress;

    return fromImageSize * inverseProgress + toImageSize * progress;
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

FloatSize StyleImageRenderer::fixedSize(const Style::ColorImage&, const RenderElement&)
{
    return { };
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

FloatSize StyleImageRenderer::fixedSize(const Style::PaintImage&, const RenderElement&)
{
    return { };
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

FloatSize StyleImageRenderer::fixedSize(const Style::NamedImage&, const RenderElement&)
{
    return { };
}


bool StyleImageRenderer::knownToBeOpaque(const Style::FilterImage&, const RenderElement&)
{
    return false;
}

FloatSize StyleImageRenderer::fixedSize(const Style::FilterImage& descriptor, const RenderElement& renderer)
{
    if (RefPtr image = descriptor.m_image)
        return StyleImageRenderer(*image).imageSize(&renderer, 1);
    return { };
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

FloatSize StyleImageRenderer::fixedSize(const Style::GradientImage&, const RenderElement&)
{
    return { };
}








bool StyleImageRenderer::isLoaded(const RenderElement* renderer) const
{
    RefPtr<const Style::Image> selected = m_descriptor.selectedImage();
    if (!selected)
        return { };
    if (auto* descriptor = dynamicDowncast<Style::CachedImage>(*selected))
        return isLoaded(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::CrossfadeImage>(*selected))
        return isLoaded(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::FilterImage>(*selected))
        return isLoaded(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::GradientImage>(*selected))
        return isLoaded(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::ColorImage>(*selected))
        return isLoaded(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::NamedImage>(*selected))
        return isLoaded(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::PaintImage>(*selected))
        return isLoaded(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::InvalidImage>(*selected))
        return isLoaded(*descriptor, renderer);
    RELEASE_ASSERT_NOT_REACHED();
}

bool StyleImageRenderer::canRender(const RenderElement* renderer, float multiplier) const
{
    RefPtr<const Style::Image> selected = m_descriptor.selectedImage();
    if (!selected)
        return { };
    if (auto* descriptor = dynamicDowncast<Style::CachedImage>(*selected))
        return canRender(*descriptor, renderer, multiplier);
    if (auto* descriptor = dynamicDowncast<Style::CrossfadeImage>(*selected))
        return canRender(*descriptor, renderer, multiplier);
    if (auto* descriptor = dynamicDowncast<Style::FilterImage>(*selected))
        return canRender(*descriptor, renderer, multiplier);
    if (auto* descriptor = dynamicDowncast<Style::GradientImage>(*selected))
        return canRender(*descriptor, renderer, multiplier);
    if (auto* descriptor = dynamicDowncast<Style::ColorImage>(*selected))
        return canRender(*descriptor, renderer, multiplier);
    if (auto* descriptor = dynamicDowncast<Style::NamedImage>(*selected))
        return canRender(*descriptor, renderer, multiplier);
    if (auto* descriptor = dynamicDowncast<Style::PaintImage>(*selected))
        return canRender(*descriptor, renderer, multiplier);
    if (auto* descriptor = dynamicDowncast<Style::InvalidImage>(*selected))
        return canRender(*descriptor, renderer, multiplier);
    RELEASE_ASSERT_NOT_REACHED();
}

bool StyleImageRenderer::currentFrameIsComplete(const RenderElement* renderer) const
{
    RefPtr<const Style::Image> selected = m_descriptor.selectedImage();
    if (!selected)
        return { };
    if (auto* descriptor = dynamicDowncast<Style::CachedImage>(*selected))
        return currentFrameIsComplete(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::CrossfadeImage>(*selected))
        return currentFrameIsComplete(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::FilterImage>(*selected))
        return currentFrameIsComplete(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::GradientImage>(*selected))
        return currentFrameIsComplete(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::ColorImage>(*selected))
        return currentFrameIsComplete(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::NamedImage>(*selected))
        return currentFrameIsComplete(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::PaintImage>(*selected))
        return currentFrameIsComplete(*descriptor, renderer);
    if (auto* descriptor = dynamicDowncast<Style::InvalidImage>(*selected))
        return currentFrameIsComplete(*descriptor, renderer);
    RELEASE_ASSERT_NOT_REACHED();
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

FloatSize StyleImageRenderer::imageSize(const RenderElement* renderer, float multiplier, ImageSizeType sizeType) const
{
    RefPtr<const Style::Image> selected = m_descriptor.selectedImage();
    if (!selected)
        return { };
    if (auto* descriptor = dynamicDowncast<Style::CachedImage>(*selected))
        return imageSize(*descriptor, renderer, multiplier, sizeType);
    if (auto* descriptor = dynamicDowncast<Style::CrossfadeImage>(*selected))
        return imageSize(*descriptor, renderer, multiplier, sizeType);
    if (auto* descriptor = dynamicDowncast<Style::FilterImage>(*selected))
        return imageSize(*descriptor, renderer, multiplier, sizeType);
    if (auto* descriptor = dynamicDowncast<Style::GradientImage>(*selected))
        return imageSize(*descriptor, renderer, multiplier, sizeType);
    if (auto* descriptor = dynamicDowncast<Style::ColorImage>(*selected))
        return imageSize(*descriptor, renderer, multiplier, sizeType);
    if (auto* descriptor = dynamicDowncast<Style::NamedImage>(*selected))
        return imageSize(*descriptor, renderer, multiplier, sizeType);
    if (auto* descriptor = dynamicDowncast<Style::PaintImage>(*selected))
        return imageSize(*descriptor, renderer, multiplier, sizeType);
    if (auto* descriptor = dynamicDowncast<Style::InvalidImage>(*selected))
        return imageSize(*descriptor, renderer, multiplier, sizeType);
    RELEASE_ASSERT_NOT_REACHED();
}

void StyleImageRenderer::computeIntrinsicDimensions(const RenderElement* renderer, float& width, float& height, FloatSize& ratio) const
{
    RefPtr<const Style::Image> selected = m_descriptor.selectedImage();
    if (!selected)
        return;
    if (auto* descriptor = dynamicDowncast<Style::CachedImage>(*selected))
        return computeIntrinsicDimensions(*descriptor, renderer, width, height, ratio);
    if (auto* descriptor = dynamicDowncast<Style::CrossfadeImage>(*selected))
        return computeIntrinsicDimensions(*descriptor, renderer, width, height, ratio);
    if (auto* descriptor = dynamicDowncast<Style::FilterImage>(*selected))
        return computeIntrinsicDimensions(*descriptor, renderer, width, height, ratio);
    if (auto* descriptor = dynamicDowncast<Style::GradientImage>(*selected))
        return computeIntrinsicDimensions(*descriptor, renderer, width, height, ratio);
    if (auto* descriptor = dynamicDowncast<Style::ColorImage>(*selected))
        return computeIntrinsicDimensions(*descriptor, renderer, width, height, ratio);
    if (auto* descriptor = dynamicDowncast<Style::NamedImage>(*selected))
        return computeIntrinsicDimensions(*descriptor, renderer, width, height, ratio);
    if (auto* descriptor = dynamicDowncast<Style::PaintImage>(*selected))
        return computeIntrinsicDimensions(*descriptor, renderer, width, height, ratio);
    if (auto* descriptor = dynamicDowncast<Style::InvalidImage>(*selected))
        return computeIntrinsicDimensions(*descriptor, renderer, width, height, ratio);
    RELEASE_ASSERT_NOT_REACHED();
}

void StyleImageRenderer::setContainerContextForRenderer(const RenderElement& renderer, const FloatSize& size, float zoom, const WTF::URL& url) const
{
    if (auto* cursor = dynamicDowncast<Style::CursorImage>(m_descriptor))
        return setContainerContextForRenderer(*cursor, renderer, size, zoom, url);
    RefPtr<const Style::Image> selected = m_descriptor.selectedImage();
    if (!selected)
        return;
    if (auto* descriptor = dynamicDowncast<Style::CachedImage>(*selected))
        return setContainerContextForRenderer(*descriptor, renderer, size, zoom, url);
    if (auto* descriptor = dynamicDowncast<Style::CrossfadeImage>(*selected))
        return setContainerContextForRenderer(*descriptor, renderer, size, zoom, url);
    if (auto* descriptor = dynamicDowncast<Style::FilterImage>(*selected))
        return setContainerContextForRenderer(*descriptor, renderer, size, zoom, url);
    if (auto* descriptor = dynamicDowncast<Style::GradientImage>(*selected))
        return setContainerContextForRenderer(*descriptor, renderer, size, zoom, url);
    if (auto* descriptor = dynamicDowncast<Style::ColorImage>(*selected))
        return setContainerContextForRenderer(*descriptor, renderer, size, zoom, url);
    if (auto* descriptor = dynamicDowncast<Style::NamedImage>(*selected))
        return setContainerContextForRenderer(*descriptor, renderer, size, zoom, url);
    if (auto* descriptor = dynamicDowncast<Style::PaintImage>(*selected))
        return setContainerContextForRenderer(*descriptor, renderer, size, zoom, url);
    if (auto* descriptor = dynamicDowncast<Style::InvalidImage>(*selected))
        return setContainerContextForRenderer(*descriptor, renderer, size, zoom, url);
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

void StyleImageRenderer::addClient(RenderElement& renderer) const
{
    return const_cast<Style::Image&>(m_descriptor).addClient(renderer.styleImageClient());
}

void StyleImageRenderer::removeClient(RenderElement& renderer) const
{
    return const_cast<Style::Image&>(m_descriptor).removeClient(renderer.styleImageClient());
}

bool StyleImageRenderer::hasClient(RenderElement& renderer) const
{
    return m_descriptor.hasClient(renderer.styleImageClient());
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

}

namespace WebCore::StyleCompose {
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
        && StyleCompose::StyleImageRenderer(*image).knownToBeOpaque(renderer);
}

}

namespace WebCore::StyleCompose {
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
        && StyleCompose::StyleImageRenderer(*image).knownToBeOpaque(renderer);
}

}
