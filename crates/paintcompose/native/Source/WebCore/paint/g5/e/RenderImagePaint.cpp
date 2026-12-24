/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 *           (C) 2000 Dirk Mueller (mueller@kde.org)
 *           (C) 2006 Allan Sandfeld Jensen (kde@carewolf.com)
 *           (C) 2006 Samuel Weinig (sam.weinig@gmail.com)
 * Copyright (C) 2003-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2010 Google Inc. All rights reserved.
 * Copyright (C) Research In Motion Limited 2011-2012. All rights reserved.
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

// RenderImage's paint half (G5 E): the image, the missing-image state, the area focus ring and the opacity facts of a painted image.
// These are RenderImage member definitions moved here unchanged from rendering/RenderImage.cpp. The members it forwards are defined
// here as RenderImage::<name>Implementation and reached through IntegratedRenderReplacedPaint; the ones only paint code calls keep
// their names.

#include "config.h"
#include "RenderImage.h"

#include "AXNotificationSink.h"
#include "BitmapImage.h"
#include "CachedImage.h"
#include "CachedImageRendererInputs.h"
#include "FontCache.h"
#include "FontCascadeInlines.h"
#include "DocumentEditing.h"
#include "GeometryUtilities.h"
#include "GraphicsContext.h"
#include "HTMLAreaElement.h"
#include "HTMLImageElement.h"
#include "HTMLInputElement.h"
#include "HTMLMapElement.h"
#include "HTMLNames.h"
#include "HitTestResult.h"
#include "ImageOverlay.h"
#include "InlineIteratorBoxInlines.h"
#include "InlineIteratorInlineBox.h"
#include "InlineIteratorLineBox.h"
#include "LineSelection.h"
#include "LogicalSelectionOffsetCachesInlines.h"
#include "PaintInfo.h"
#include "PlatformRenderTheme.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderChildIterator.h"
#include "RenderElementInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderFragmentedFlow.h"
#include "RenderImageResource.h"
#include "RenderObjectInlines.h"
#include "RenderTheme.h"
#include "RenderView.h"
#include "SVGElementTypeHelpers.h"
#include "SVGSVGElement.h"
#include "SelectionGeometry.h"
#include "Settings.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+InitialInlines.h"
#include "TextPainter.h"
#include <wtf/StackStats.h>
#include <wtf/TypeCasts.h>
#include <wtf/TZoneMallocInlines.h>
#if ENABLE(MULTI_REPRESENTATION_HEIC)
#include "MultiRepresentationHEICMetrics.h"
#endif
#if USE(CG)
#include "PDFDocumentImage.h"
#endif
#if ENABLE(SPATIAL_IMAGE_CONTROLS)
#include "SpatialImageControls.h"
#endif
#include <WebCore/RenderReplacedStageClients.h>

namespace WebCore {

using namespace HTMLNames;

void RenderImage::paintIncompleteImageOutline(PaintInfo& paintInfo, LayoutPoint paintOffset, LayoutUnit borderWidth) const
{
    auto contentSize = this->contentBoxSize();
    if (contentSize.width() <= 2 || contentSize.height() <= 2)
        return;

    auto borderWidths = this->borderWidths();
    auto padding = this->padding();

    // Draw an outline rect where the image should be.
    GraphicsContext& context = paintInfo.context();
    context.setStrokeStyle(StrokeStyle::SolidStroke);
    context.setStrokeColor(Color::lightGray);
    context.setFillColor(Color::transparentBlack);
    context.drawRect(snapRectToDevicePixels(LayoutRect({ paintOffset.x() + borderWidths.left() + padding.left(), paintOffset.y() + borderWidths.top() + padding.top() }, contentSize), protect(document())->deviceScaleFactor()), borderWidth);
}

// An image that is made here, such as filter() or a gradient, has no file.
static bool hasImageToPaint(const RenderImageResource& resource)
{
    return resource.cachedImage() || resource.imagePtr();
}

static bool NODELETE isDeferredImage(Element* element)
{
    auto* image = dynamicDowncast<HTMLImageElement>(element);
    return image && image->isDeferred();
}

void RenderImage::paintMissingImageState(PaintInfo& paintInfo, const LayoutPoint& paintOffset) const
{
    if (paintInfo.phase == PaintPhase::Selection)
        return;

    if (paintInfo.phase == PaintPhase::Foreground)
        viewHost().addRelevantUnpaintedObject(*this, visualOverflowRect());

    float deviceScaleFactor = protect(document())->deviceScaleFactor();
    LayoutUnit missingImageBorderWidth(1 / deviceScaleFactor);

    paintIncompleteImageOutline(paintInfo, paintOffset, missingImageBorderWidth);

    auto contentSize = this->contentBoxSize();
    if (contentSize.width() <= 2 || contentSize.height() <= 2)
        return;

    auto borderWidths = this->borderWidths();
    auto padding = this->padding();

    bool errorPictureDrawn = false;
    LayoutSize imageOffset;
    // When calculating the usable dimensions, exclude the pixels of
    // the outline rect so the error image/alt text doesn't draw on it.
    LayoutSize usableSize = contentSize - LayoutSize(2 * missingImageBorderWidth, 2 * missingImageBorderWidth);

    RefPtr image = imageResource().image();
    auto& context = paintInfo.context();

    if (shouldDisplayBrokenImageIcon() && !image->isNull() && usableSize.width() >= image->width() && usableSize.height() >= image->height()) {
        // Call brokenImage() explicitly to ensure we get the broken image icon at the appropriate resolution.
        auto brokenImageAndImageScaleFactor = protect(cachedImage())->brokenImage(deviceScaleFactor);
        image = brokenImageAndImageScaleFactor.first;
        FloatSize imageSize = image->size();
        imageSize.scale(1 / brokenImageAndImageScaleFactor.second);

        // Center the error image, accounting for border and padding.
        LayoutUnit centerX { (usableSize.width() - imageSize.width()) / 2 };
        if (centerX < 0)
            centerX = 0;
        LayoutUnit centerY { (usableSize.height() - imageSize.height()) / 2 };
        if (centerY < 0)
            centerY = 0;
        imageOffset = LayoutSize(borderWidths.left() + padding.left() + centerX + missingImageBorderWidth, borderWidths.top() + padding.top() + centerY + missingImageBorderWidth);

        context.drawImage(*image, snapRectToDevicePixels(LayoutRect(paintOffset + imageOffset, imageSize), deviceScaleFactor), { imageOrientation() });
        errorPictureDrawn = true;
    }

    if (m_altText.isEmpty())
        return;

    auto& style = this->style();
    auto& fontCascade = style.fontCascade();
    auto& fontMetrics = fontCascade.metricsOfPrimaryFont();
    auto isHorizontal = writingMode().isHorizontal();
    auto encodedDisplayString = protect(document())->displayStringModifiedByEncoding(m_altText);
    auto textRun = RenderBlock::constructTextRun(encodedDisplayString, style, ExpansionBehavior::defaultBehavior(), RespectDirection | RespectDirectionOverride);
    auto textWidth = LayoutUnit { fontCascade.width(textRun) };

    auto hasRoomForAltText = [&] {
        // Only draw the alt text if it fits within the content box (content width) and above the error image (content height).
        // Error picture is always visually below the text regardless of writing direction.
        auto availableLogicalWidth = isHorizontal ? usableSize.width() : (errorPictureDrawn ? imageOffset.height() : usableSize.height());
        if (availableLogicalWidth < textWidth)
            return false;
        auto availableLogicalHeight = isHorizontal ? (errorPictureDrawn ? imageOffset.height() : usableSize.height()) : usableSize.width();
        return availableLogicalHeight >= fontMetrics.height();
    };

    if (!hasRoomForAltText())
        return;

    context.setFillColor(style.visitedDependentColorApplyingColorFilter());
    if (isHorizontal) {
        auto altTextLocation = [&]() -> LayoutPoint {
            auto contentHorizontalOffset = LayoutUnit { borderWidths.left() + padding.left() + (paddingWidth / 2) - missingImageBorderWidth };
            auto contentVerticalOffset = LayoutUnit { borderWidths.top() + padding.top() + fontMetrics.ascent() + (paddingHeight / 2) - missingImageBorderWidth };
            if (!style.writingMode().isInlineLeftToRight())
                contentHorizontalOffset += contentSize.width() - textWidth;
            return paintOffset + LayoutPoint { contentHorizontalOffset, contentVerticalOffset };
        };
        auto textOrigin = altTextLocation();
        textOrigin.setY(roundToDevicePixel(LayoutUnit { textOrigin.y() }, protect(document())->deviceScaleFactor()));
        context.drawBidiText(fontCascade, textRun, textOrigin);
    } else {
        // FIXME: TextBoxPainter has this logic already, maybe we should transition to some painter class.
        auto contentLogicalHeight = fontMetrics.height();
        auto adjustedPaintOffset = LayoutPoint { paintOffset.x(), paintOffset.y() - contentLogicalHeight };

        auto visualLeft = borderBoxSize().width() / 2 - contentLogicalHeight / 2;
        auto visualRight = visualLeft + contentLogicalHeight;
        if (writingMode().isBlockFlipped())
            visualLeft = borderBoxSize().width() - visualRight;
        visualLeft += adjustedPaintOffset.x();

        visualLeft = roundToDevicePixel(visualLeft, protect(document())->deviceScaleFactor());
        adjustedPaintOffset.setY(roundToDevicePixel(adjustedPaintOffset.y(), protect(document())->deviceScaleFactor()));

        auto rotationRect = LayoutRect { visualLeft, adjustedPaintOffset.y(), textWidth, contentLogicalHeight };
        context.concatCTM(rotation(rotationRect, RotationDirection::Clockwise));
        auto textOrigin = LayoutPoint { visualLeft, adjustedPaintOffset.y() + fontCascade.metricsOfPrimaryFont().ascent() };
        context.drawBidiText(fontCascade, textRun, roundPointToDevicePixels(textOrigin, protect(document())->deviceScaleFactor()));
        context.concatCTM(rotation(rotationRect, RotationDirection::Counterclockwise));
    }
}

void RenderImage::paintReplacedImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    ASSERT(!isSkippedContentRoot(*this));

    GraphicsContext& context = paintInfo.context();
    if (context.invalidatingImagesWithAsyncDecodes()) {
        if (cachedImage() && cachedImage()->isClientWaitingForAsyncDecoding(cachedImageClient()))
            protect(cachedImage())->removeAllClientsWaitingForAsyncDecoding();
        return;
    }

    auto contentBoxRect = this->contentBoxRect();
    float deviceScaleFactor = protect(document())->deviceScaleFactor();
    LayoutUnit missingImageBorderWidth(1 / deviceScaleFactor);

    if (isDeferredImage(element()))
        return;

    if (context.detectingContentfulPaint()) {
        if (!context.contentfulPaintDetected() && cachedImage() && protect(cachedImage())->canRender(cachedImageRendererInputs(this), deviceScaleFactor) && !contentBoxRect.isEmpty())
            context.setContentfulPaintDetected();
        return;
    }

    if (!hasImageToPaint(imageResource()) || shouldDisplayBrokenImageIcon()) {
        paintMissingImageState(paintInfo, paintOffset);
        return;
    }
    
    if (contentBoxRect.isEmpty())
        return;

    bool showBorderForIncompleteImage = settings().incompleteImageBorderEnabled();

    RefPtr<Image> img = imageResource().image(flooredIntSize(contentBoxRect.size()));
    if (!img || img->isNull()) {
        if (showBorderForIncompleteImage)
            paintIncompleteImageOutline(paintInfo, paintOffset, missingImageBorderWidth);

        if (paintInfo.phase == PaintPhase::Foreground)
            viewHost().addRelevantUnpaintedObject(*this, visualOverflowRect());
        return;
    }

    contentBoxRect.moveBy(paintOffset);

    // For SVGs without intrinsic dimensions (no width/height/viewBox), use
    // contentBoxRect for painting. Images without intrinsic dimensions
    // fill the object area, so object-fit should have no effect.
    LayoutRect replacedContentRect;
    if (isDimensionlessSVG())
        replacedContentRect = contentBoxRect;
    else {
        replacedContentRect = this->replacedContentRect();
        replacedContentRect.moveBy(paintOffset);
    }

    LayoutRect paintRect = replacedContentRect;
    if (!isDimensionlessSVG())
        paintRect = computePaintRectForObjectViewBox(replacedContentRect);

    bool clip = !contentBoxRect.contains(paintRect);
    GraphicsContextStateSaver stateSaver(context, clip);
    if (clip)
        context.clip(contentBoxRect);

    ImageDrawResult result = paintIntoRect(paintInfo, snapRectToDevicePixels(paintRect, deviceScaleFactor));

    if (showBorderForIncompleteImage && (result != ImageDrawResult::DidDraw || (cachedImage() && cachedImage()->isLoading())))
        paintIncompleteImageOutline(paintInfo, paintOffset, missingImageBorderWidth);

    if (cachedImage() && paintInfo.phase == PaintPhase::Foreground && !context.paintingDisabled()) {
        // For now, count images as unpainted if they are still progressively loading. We may want
        // to refine this in the future to account for the portion of the image that has painted.
        LayoutRect visibleRect = intersection(replacedContentRect, contentBoxRect);
        if (cachedImage()->isLoading() || result == ImageDrawResult::DidRequestDecoding)
            viewHost().addRelevantUnpaintedObject(*this, visibleRect);
        else
            viewHost().addRelevantRepaintedObject(*this, visibleRect);
    }
}

void RenderImage::paintImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    RenderReplaced::paint(paintInfo, paintOffset);

    if (paintInfo.phase == PaintPhase::Outline)
        paintAreaElementFocusRing(paintInfo, paintOffset);
}

void RenderImage::paintAreaElementFocusRing(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    if (protect(document())->printing() || !editing().isFocusedAndActive())
        return;
    
    if (paintInfo.context().paintingDisabled() && !paintInfo.context().performingPaintInvalidation())
        return;

    RefPtr areaElement = dynamicDowncast<HTMLAreaElement>(document().focusedElement());
    if (!areaElement || areaElement->imageElement() != element())
        return;

    auto* areaElementStyle = areaElement->computedStyle();
    if (!areaElementStyle)
        return;

    auto outlineWidth = Style::evaluate<float>(areaElementStyle->usedOutlineWidth(), areaElementStyle->usedZoomForLength(), areaElementStyle->deviceScaleFactor());
    if (!outlineWidth)
        return;

    // Even if the theme handles focus ring drawing for entire elements, it won't do it for
    // an area within an image, so we don't call RenderTheme::supportsFocusRing here.
    auto path = areaElement->computePathForFocusRing(borderBoxSize());
    if (path.isEmpty())
        return;

    AffineTransform zoomTransform;
    zoomTransform.scale(style().usedZoom());
    path.transform(zoomTransform);

    auto adjustedOffset = paintOffset;
    adjustedOffset.moveBy(location());
    path.translate(toFloatSize(adjustedOffset));

    auto styleOptions = styleColorOptions();
    styleOptions.add(StyleColorOptions::UseSystemAppearance);
    paintInfo.context().drawFocusRing(path, outlineWidth, RenderTheme::singleton().focusRingColor(styleOptions), style().usedZoom());
}

ImageDrawResult RenderImage::paintIntoRect(PaintInfo& paintInfo, const FloatRect& rect)
{
    if (!hasImageToPaint(imageResource()) || imageResource().errorOccurred() || rect.width() <= 0 || rect.height() <= 0)
        return ImageDrawResult::DidNothing;

    RefPtr<Image> img = imageResource().image(flooredIntSize(rect.size()));
    if (!img || img->isNull())
        return ImageDrawResult::DidNothing;

    // FIXME: Document when image != img.get().
    RefPtr image = imageResource().image();

    ImagePaintingOptions options = {
        CompositeOperator::SourceOver,
        decodingModeForImageDraw(*image, paintInfo),
        imageOrientation(),
        image ? chooseInterpolationQuality(paintInfo.context(), *image, image.get(), LayoutSize(rect.size())) : InterpolationQuality::Default,
        settings().imageSubsamplingEnabled() ? AllowImageSubsampling::Yes : AllowImageSubsampling::No,
        settings().showDebugBorders() ? ShowDebugBackground::Yes : ShowDebugBackground::No,
#if USE(SKIA)
        StrictImageClamping::No,
#endif
        paintInfo.paintBehavior.contains(PaintBehavior::DrawsHDRContent) ? DrawsHDRContent::Yes : DrawsHDRContent::No,
        settings().hdrAcceleratedApplyGainMapEnabled() ? AllowAcceleratedApplyGainMap::Yes : AllowAcceleratedApplyGainMap::No,
        style().dynamicRangeLimit().toPlatformDynamicRangeLimit()
    };

    auto drawResult = ImageDrawResult::DidNothing;
#if ENABLE(MULTI_REPRESENTATION_HEIC)
    if (isMultiRepresentationHEIC())
        drawResult = paintInfo.context().drawMultiRepresentationHEIC(*img, style().fontCascade().primaryFont(), rect, options);
#endif

    if (drawResult == ImageDrawResult::DidNothing)
        drawResult = paintInfo.context().drawImage(*img, rect, options);

    if (RefPtr cachedImage = imageResource().cachedImage(); cachedImage && drawResult == ImageDrawResult::DidRequestDecoding)
        cachedImage->addClientWaitingForAsyncDecoding(protect(cachedImageClient()));

#if USE(SYSTEM_PREVIEW)
    RefPtr imageElement = dynamicDowncast<HTMLImageElement>(element());
    if (imageElement && imageElement->isSystemPreviewImage() && drawResult == ImageDrawResult::DidDraw && imageElement->document().settings().systemPreviewEnabled())
        theme().paintSystemPreviewBadge(*img, paintInfo, rect);
#endif

    if (element() && !paintInfo.context().paintingDisabled())
        protect(element())->setHasEverPaintedImages(true);

    return drawResult;
}

bool RenderImage::foregroundIsKnownToBeOpaqueInRectImplementation(const LayoutRect& localRect, unsigned maxDepthToTest) const
{
    UNUSED_PARAM(maxDepthToTest);
    if (!imageResource().cachedImage() || imageResource().errorOccurred())
        return false;
    if (cachedImage() && !cachedImage()->isLoaded())
        return false;
    if (!contentBoxRect().contains(localRect))
        return false;
    auto backgroundClip = style().backgroundLayers().usedFirst().clip();
    // Background paints under borders.
    if (backgroundClip == FillBox::BorderBox && style().border().hasBorder() && !borderObscuresBackground())
        return false;
    // Background shows in padding area.
    if ((backgroundClip == FillBox::BorderBox || backgroundClip == FillBox::PaddingBox) && !Style::isKnownZero(style().paddingBox()))
        return false;
    // Object-fit may leave parts of the content box empty.
    if (auto objectFit = style().objectFit(); objectFit != ObjectFit::Fill && objectFit != ObjectFit::Cover)
        return false;

    // object-view-box's inset() can be negative, making the view box a superset of the natural
    // size, in which case the painted image is smaller than replacedContentRect() and leaves gaps.
    if (!objectViewBoxIsContainedWithinNaturalSize())
        return false;

    if (style().objectPosition() != Style::ComputedStyle::initialObjectPosition())
        return false;

    // Check for image with alpha.
    if (!cachedImage())
        return false;
    RefPtr image = protect(cachedImage())->imageForRenderer(this);
    return image && image->currentFrameKnownToBeOpaque();
}

bool RenderImage::computeBackgroundIsKnownToBeObscuredImplementation(const LayoutPoint& paintOffset)
{
    if (!hasBackground())
        return false;

    LayoutRect paintedExtent;
    if (!getBackgroundPaintedExtent(paintOffset, paintedExtent))
        return false;
    return foregroundIsKnownToBeOpaqueInRect(paintedExtent, 0);
}

} // namespace WebCore
