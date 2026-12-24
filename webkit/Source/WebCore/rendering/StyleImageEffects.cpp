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
#include "ImageQualityController.h"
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
namespace WebCore {
RefPtr<WebCore::Image> StyleImageRenderer::image(const Style::CrossfadeImage& descriptor, const RenderElement* renderer, const FloatSize& size, const GraphicsContext& destinationContext, bool isForFirstLine)
{
    if (!renderer)
        return &WebCore::Image::nullImage();

    if (size.isEmpty())
        return nullptr;

    if (!descriptor.m_from || !descriptor.m_to)
        return &WebCore::Image::nullImage();

    auto fromImage = StyleImageRenderer(*protect(descriptor.m_from)).image(renderer, size, destinationContext, isForFirstLine);
    auto toImage = StyleImageRenderer(*protect(descriptor.m_to)).image(renderer, size, destinationContext, isForFirstLine);

    if (!fromImage || !toImage)
        return &WebCore::Image::nullImage();

    RefPtr protectedFromImage = fromImage;
    RefPtr protectedToImage = toImage;

    if (RefPtr fromSVGImage = protectedFromImage; fromSVGImage->isSVGImage()) {
        auto fromURL = descriptor.m_cachedFromImage ? protect(descriptor.m_cachedFromImage)->url() : WTF::URL();
        if (RefPtr containerImage = fromSVGImage->createForContainer(size, 1, fromURL))
            protectedFromImage = WTF::move(containerImage);
    }
    if (RefPtr toSVGImage = protectedToImage; toSVGImage->isSVGImage()) {
        auto toURL = descriptor.m_cachedToImage ? protect(descriptor.m_cachedToImage)->url() : WTF::URL();
        if (RefPtr containerImage = toSVGImage->createForContainer(size, 1, toURL))
            protectedToImage = WTF::move(containerImage);
    }

    return CrossfadeGeneratedImage::create(*protectedFromImage, *protectedToImage, descriptor.m_progress.value.value, fixedSize(descriptor, *renderer), size);
}

RefPtr<WebCore::Image> StyleImageRenderer::image(const Style::FilterImage& descriptor, const RenderElement* renderElement, const FloatSize& size, const GraphicsContext& destinationContext, bool isForFirstLine)
{
    CheckedPtr renderer = renderElement;
    if (!renderer)
        return &WebCore::Image::nullImage();

    if (size.isEmpty())
        return nullptr;

    RefPtr styleImage = descriptor.m_image;
    if (!styleImage)
        return &WebCore::Image::nullImage();

    auto image = StyleImageRenderer(*styleImage).image(renderer, size, destinationContext, isForFirstLine);
    if (!image || image->isNull())
        return &WebCore::Image::nullImage();

    auto preferredFilterRenderingModes = renderer->viewHost().preferredFilterRenderingModes(destinationContext);
    auto sourceImageRect = FloatRect { { }, size };

    auto renderingOptions(protect(renderer->settings())->showDebugBorders() ? std::make_optional(FilterRenderingOption::ShowDebugOverlay) : std::nullopt);
    auto cssFilter = CSSFilterRenderer::create(const_cast<RenderElement&>(*renderer), descriptor.m_filter, {
            .referenceBox = sourceImageRect,
            .filterRegion = sourceImageRect,
            .scale = { 1, 1 },
        }, preferredFilterRenderingModes, renderingOptions, NullGraphicsContext());
    if (!cssFilter)
        return &WebCore::Image::nullImage();

    cssFilter->setFilterRegion(sourceImageRect);

    auto sourceImage = ImageBuffer::create(size, destinationContext.renderingMode(), RenderingPurpose::DOM, 1, DestinationColorSpace::SRGB(), PixelFormat::BGRA8, renderer->hostWindow());
    if (!sourceImage)
        return &WebCore::Image::nullImage();

    auto filteredImage = sourceImage->filteredNativeImage(*cssFilter, [&](GraphicsContext& context) {
        // The image is brought to its final size here, before the filter, so this is where `image-rendering` counts.
        auto interpolationQuality = ImageQualityController::interpolationQualityFromStyle(renderer->style()).value_or(InterpolationQuality::Default);
        context.drawImage(*image, sourceImageRect, { interpolationQuality });
    });
    if (!filteredImage)
        return &WebCore::Image::nullImage();
    return BitmapImage::create(WTF::move(filteredImage));
}

}
