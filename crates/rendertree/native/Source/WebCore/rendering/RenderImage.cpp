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

#include "config.h"
#include "RenderImage.h"

#include "ContainerNodeInlines.h"
#include "DocumentSVG.h"
#include "FontCascadeInlines.h"
#include "GeometryUtilities.h"
#include "HTMLAreaElement.h"
#include "HTMLImageElement.h"
#include "HTMLInputElement.h"
#include "HTMLMapElement.h"
#include "HitTestResult.h"
#include "ImageOverlay.h"
#include "InlineIteratorBoxInlines.h"
#include "LineSelection.h"
#include "LogicalSelectionOffsetCachesInlines.h"
#include "RenderObjectInlines.h"
#include "SVGDocument.h"
#include "SVGSVGElement.h"
#include "SelectionGeometry.h"
#include <WebCore/RenderReplacedStageClients.h>
#include <WebCore/RenderReplacedStageState.h>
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

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderImage);

// FIXME: This doesn't behave correctly for floating or positioned images, but WebCore doesn't handle those well
// during selection creation yet anyway.
// FIXME: We can't tell whether or not we contain the start or end of the selected Range using only the offsets
// of the start and end, we need to know the whole Position.
void RenderImage::collectSelectionGeometries(Vector<SelectionGeometry>& geometries, unsigned, unsigned)
{
    RenderBlock* containingBlock = this->containingBlock();

    IntRect imageRect;
    // FIXME: It doesn't make sense to package line bounds into SelectionGeometry. We should find
    // the right and left extent of the selection once for the entire selected Range, perhaps
    // using the Range's common ancestor.
    IntRect lineExtentRect;
    bool isFirstOnLine = false;
    bool isLastOnLine = false;

    auto run = InlineIterator::boxFor(*this);
    if (!run) {
        // This is a block image.
        imageRect = IntRect(0, 0, borderBoxWidth(), borderBoxHeight());
        isFirstOnLine = true;
        isLastOnLine = true;
        lineExtentRect = imageRect;
        if (containingBlock->isHorizontalWritingMode()) {
            lineExtentRect.setX(containingBlock->x());
            lineExtentRect.setWidth(containingBlock->borderBoxWidth());
        } else {
            lineExtentRect.setY(containingBlock->y());
            lineExtentRect.setHeight(containingBlock->borderBoxHeight());
        }
    } else {
        auto selectionLogicalRect = LineSelection::logicalRect(*run->lineBox());
        int selectionTop = !containingBlock->writingMode().isBlockFlipped() ? selectionLogicalRect.y() - logicalTop() : logicalBottom() - selectionLogicalRect.maxY();
        int selectionHeight = selectionLogicalRect.height();
        imageRect = IntRect { 0,  selectionTop, logicalWidth(), selectionHeight };
        isFirstOnLine = !run->nextLineLeftwardOnLine();
        isLastOnLine = !run->nextLineRightwardOnLine();
        LogicalSelectionOffsetCaches cache(*containingBlock);
        LayoutUnit leftOffset = containingBlock->logicalLeftSelectionOffset(*containingBlock, LayoutUnit(run->logicalTop()), cache);
        LayoutUnit rightOffset = containingBlock->logicalRightSelectionOffset(*containingBlock, LayoutUnit(run->logicalTop()), cache);
        lineExtentRect = IntRect(leftOffset - logicalLeft(), imageRect.y(), rightOffset - leftOffset, imageRect.height());
        if (!run->isHorizontal()) {
            imageRect = imageRect.transposedRect();
            lineExtentRect = lineExtentRect.transposedRect();
        }
    }

    bool isFixed = false;
    auto absoluteQuad = localToAbsoluteQuad(FloatRect(imageRect), MapCoordinatesMode::UseTransforms, &isFixed);
    auto lineExtentBounds = localToAbsoluteQuad(FloatRect(lineExtentRect)).enclosingBoundingBox();
    if (!containingBlock->isHorizontalWritingMode())
        lineExtentBounds = lineExtentBounds.transposedRect();

    // FIXME: We should consider either making SelectionGeometry a struct or better organize its optional fields into
    // an auxiliary struct to simplify its initialization.
    geometries.append(SelectionGeometry(absoluteQuad, SelectionRenderingBehavior::CoalesceBoundingRects, containingBlock->writingMode().bidiDirection(), lineExtentBounds.x(), lineExtentBounds.maxX(), lineExtentBounds.maxY(), 0, false /* line break */, isFirstOnLine, isLastOnLine, false /* contains start */, false /* contains end */, containingBlock->writingMode().isHorizontal(), isFixed, view().pageNumberForBlockProgressionOffset(absoluteQuad.enclosingBoundingBox().x())));
}

using namespace HTMLNames;

RenderImage::RenderImage(Type type, Element& element, Style::ComputedStyle&& style, OptionSet<ReplacedFlag> flags, Style::Image* styleImage, const float imageDevicePixelRatio)
    : RenderReplaced(type, element, WTF::move(style), IntSize(), flags | ReplacedFlag::IsImage)
    , m_imageResource(makeUnique<RenderImageResource>(styleImage))
    , m_hasImageOverlay([&] {
        auto* htmlElement = dynamicDowncast<HTMLElement>(element);
        return htmlElement && ImageOverlay::hasOverlay(*htmlElement);
    }())
    , m_imageDevicePixelRatio(imageDevicePixelRatio)
{
    updateAltText();
#if ENABLE(SERVICE_CONTROLS)
    if (auto* image = dynamicDowncast<HTMLImageElement>(element))
        m_hasShadowControls = image->isImageMenuEnabled();
#endif
#if ENABLE(SPATIAL_IMAGE_CONTROLS)
    if (RefPtr image = dynamicDowncast<HTMLElement>(element))
        m_hasShadowControls = SpatialImageControls::hasSpatialImageControls(*image);
#endif
}

RenderImage::RenderImage(Type type, Element& element, Style::ComputedStyle&& style, Style::Image* styleImage, const float imageDevicePixelRatio)
    : RenderImage(type, element, WTF::move(style), ReplacedFlag::IsImage, styleImage, imageDevicePixelRatio)
{
}

RenderImage::RenderImage(Type type, Document& document, Style::ComputedStyle&& style, Style::Image* styleImage)
    : RenderReplaced(type, document, WTF::move(style), IntSize(), ReplacedFlag::IsImage)
    , m_imageResource(makeUnique<RenderImageResource>(styleImage))
{
}

// Do not add any code in below destructor. Add it to willBeDestroyed() instead.
RenderImage::~RenderImage() = default;

// Forwarding members (G5 E): the original signatures stay here (vtable slots and every caller outside
// the halves). The bodies are RenderImage::<name>Implementation in layout/algorithms/g5/e/ and
// paint/g5/e/, reached through the typed families (rendering/stage/e/RenderReplacedStageClients.h).

LayoutUnit RenderImage::computeReplacedLogicalWidth(IsComputingIntrinsicSize isComputingIntrinsicSize) const
{
    return renderReplacedLayoutClient(*this).computeReplacedLogicalWidth(*this, isComputingIntrinsicSize);
}

LayoutUnit RenderImage::computeReplacedLogicalHeight(std::optional<LayoutUnit> estimatedUsedWidth) const
{
    return renderReplacedLayoutClient(*this).computeReplacedLogicalHeight(*this, estimatedUsedWidth);
}

void RenderImage::paintReplaced(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    renderReplacedPaintClient(*this).paintReplaced(*this, paintInfo, paintOffset);
}

void RenderImage::paint(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    renderReplacedPaintClient(*this).paint(*this, paintInfo, paintOffset);
}

bool RenderImage::foregroundIsKnownToBeOpaqueInRect(const LayoutRect& localRect, unsigned maxDepthToTest) const
{
    return renderReplacedPaintClient(*this).foregroundIsKnownToBeOpaqueInRect(*this, localRect, maxDepthToTest);
}

bool RenderImage::computeBackgroundIsKnownToBeObscured(const LayoutPoint& paintOffset)
{
    return renderReplacedPaintClient(*this).computeBackgroundIsKnownToBeObscured(*this, paintOffset);
}

void RenderImage::layout()
{
    renderReplacedLayoutClient(*this).layout(*this);
}

FloatSize RenderImage::preferredAspectRatioAsSize() const
{
    return renderReplacedLayoutClient(*this).preferredAspectRatioAsSize(*this);
}

void RenderImage::willBeDestroyed()
{
    imageResource().willBeDestroyed();
    RenderReplaced::willBeDestroyed();
}

// Alt text is restricted to this maximum size, in pixels.  These are
// signed integers because they are compared with other signed values.
static const float maxAltTextWidth = 1024;
static const int maxAltTextHeight = 256;

IntSize RenderImage::imageSizeForError(CachedImage* newImage) const
{
    ASSERT_ARG(newImage, newImage);
    ASSERT_ARG(newImage, newImage->willPaintBrokenImage() || newImage->imageForRenderer(this));

    // For an image that is not the broken-image icon, the size it is drawn at, with the orientation the image data gives.
    FloatSize imageSize = newImage->willPaintBrokenImage()
        ? newImage->brokenImageSize(protect(document())->deviceScaleFactor())
        : newImage->imageSize(CachedImage::RendererInputs { .client = &cachedImageClient() });

    // imageSize() returns 0 for the error image. We need the true size of the
    // error image, so we have to get it by grabbing image() directly.
    return IntSize(paddingWidth + imageSize.width() * style().usedZoom(), paddingHeight + imageSize.height() * style().usedZoom());
}

// Sets the image height and width to fit the alt text.  Returns true if the
// image size changed.
ImageSizeChangeType RenderImage::setImageSizeForAltText(CachedImage* newImage /* = 0 */)
{
    IntSize imageSize;
    // Margen: the size of the broken-image icon is known in a program that cannot draw it.
    if (newImage && (newImage->willPaintBrokenImage() || newImage->imageForRenderer(this)))
        imageSize = imageSizeForError(newImage);
    else if (!m_altText.isEmpty() || newImage) {
        // If we'll be displaying either text or an image, add a little padding.
        imageSize = IntSize(paddingWidth, paddingHeight);
    }

    // we have an alt and the user meant it (its not a text we invented)
    if (!m_altText.isEmpty()) {
        const FontCascade& font = style().fontCascade();
        IntSize paddedTextSize(paddingWidth + std::min(ceilf(font.width(RenderBlock::constructTextRun(m_altText, style()))), maxAltTextWidth), paddingHeight + std::min(font.metricsOfPrimaryFont().intHeight(), maxAltTextHeight));
        imageSize = imageSize.expandedTo(paddedTextSize);
    }

    if (imageSize == intrinsicSize())
        return ImageSizeChangeNone;

    setIntrinsicSize(imageSize);
    return ImageSizeChangeForAltText;
}

void RenderImage::styleWillChange(Style::Difference diff, const Style::ComputedStyle& newStyle)
{
    if (!hasInitializedStyle())
        imageResource().initialize(*this);
    RenderReplaced::styleWillChange(diff, newStyle);
}

void RenderImage::styleDidChange(Style::Difference diff, const Style::ComputedStyle* oldStyle)
{
    RenderReplaced::styleDidChange(diff, oldStyle);
    if (m_needsToSetSizeForAltText) {
        if (!m_altText.isEmpty() && setImageSizeForAltText(protect(cachedImage())))
            repaintOrMarkForLayout(ImageSizeChangeForAltText);
        m_needsToSetSizeForAltText = false;
    }

    if (oldStyle && diff == Style::DifferenceResult::Layout) {
        if (oldStyle->imageOrientation() != style().imageOrientation())
            return repaintOrMarkForLayout(ImageSizeChangeNone);

#if ENABLE(MULTI_REPRESENTATION_HEIC)
        if (isMultiRepresentationHEIC() && oldStyle->fontCascade() != style().fontCascade())
            return repaintOrMarkForLayout(ImageSizeChangeNone);
#endif
    }
}

bool RenderImage::shouldCollapseToEmpty() const
{
    auto imageRepresentsNothing = [&] {
        if (!protect(element())->hasAttribute(HTMLNames::altAttr))
            return false;
        return imageResource().errorOccurred() && m_altText.isEmpty();
    };
    if (!element()) {
        // Images with no associated elements do not fall under the category of unwanted content.
        return false;
    }
    if (!isInline())
        return false;
    if (!imageRepresentsNothing())
        return false;
    return document().inNoQuirksMode() || (style().logicalWidth().isAuto() && style().logicalHeight().isAuto());
}

void RenderImage::imageChanged(WrappedImagePtr newImage, const IntRect* rect)
{
    if (renderTreeBeingDestroyed())
        return;

    if (hasVisibleBoxDecorations() || hasMask() || hasShapeOutside())
        RenderReplaced::imageChanged(newImage, rect);

    if (shouldCollapseToEmpty()) {
        // Image might need resizing when we are at the final state.
        setNeedsLayout();
    }

    if (newImage != imageResource().imagePtr() || !newImage)
        return;

    // At a zoom level of 1 the image is guaranteed to have an integer size.
    incrementVisuallyNonEmptyPixelCountIfNeeded(flooredIntSize(imageResource().imageSize(1.0f)));

    ImageSizeChangeType imageSizeChange = ImageSizeChangeNone;

    // Set image dimensions, taking into account the size of the alt text.
    if (imageResource().errorOccurred()) {
        if (!m_altText.isEmpty() && document().hasPendingStyleRecalc()) {
            ASSERT(element());
            if (element()) {
                m_needsToSetSizeForAltText = true;
                protect(element())->invalidateStyle();
            }
            return;
        }
        imageSizeChange = setImageSizeForAltText(protect(cachedImage()));
    }
    repaintOrMarkForLayout(imageSizeChange, rect);
    if (CheckedPtr cache = protect(document())->axSink())
        cache->deferRecomputeIsIgnoredIfNeeded(protect(element()));
}

void RenderImage::updateIntrinsicSizeIfNeeded(const LayoutSize& newSize)
{
    if (imageResource().errorOccurred() || !m_imageResource->cachedImage())
        return;
    setIntrinsicSize(newSize);
}

void RenderImage::updateInnerContentRect()
{
    // Propagate container size to image resource.
    IntSize containerSize = isDimensionlessSVG()
        ? flooredIntSize(contentBoxRect().size())
        : flooredIntSize(replacedContentRect().size());

    if (!containerSize.isEmpty()) {
        URL imageSourceURL;
        if (RefPtr imageElement = dynamicDowncast<HTMLImageElement>(element()))
            imageSourceURL = imageElement->currentURL();
        imageResource().setContainerContext(containerSize, imageSourceURL);
    }
}

void RenderImage::repaintOrMarkForLayout(ImageSizeChangeType imageSizeChange, const IntRect* rect)
{
    LayoutSize newIntrinsicSize = imageResource().intrinsicSize(style().usedZoom());
    LayoutSize oldIntrinsicSize = intrinsicSize();

    updateIntrinsicSizeIfNeeded(newIntrinsicSize);

    // In the case of generated image content using :before/:after/content, we might not be
    // in the render tree yet. In that case, we just need to update our intrinsic size.
    // layout() will be called after we are inserted in the tree which will take care of
    // what we are doing here.
    if (!containingBlock())
        return;

    bool imageSourceHasChangedSize = oldIntrinsicSize != newIntrinsicSize || imageSizeChange != ImageSizeChangeNone;

    if (imageSourceHasChangedSize && setNeedsLayoutIfNeededAfterIntrinsicSizeChange())
        return;

    if (everHadLayout() && !selfNeedsLayout()) {
        // The inner content rectangle is calculated during layout, but may need an update now
        // (unless the box has already been scheduled for layout). In order to calculate it, we
        // may need values from the containing block, though, so make sure that we're not too
        // early. It may be that layout hasn't even taken place once yet.

        // FIXME: we should not have to trigger another call to setContainerContextForRenderer()
        // from here, since it's already being done during layout.
        updateInnerContentRect();
    }

    if (parent()) {
        auto repaintRect = replacedContentRect();
        if (rect) {
            // The image changed rect is in source image coordinates (pre-zooming),
            // so map from the bounds of the image to the contentsBox.
            FloatSize sourceSize = imageResource().imageSizeForBox(flooredIntSize(contentBoxSize())) / style().usedZoom();
            repaintRect.intersect(enclosingIntRect(mapRect(*rect, FloatRect(FloatPoint(), sourceSize), repaintRect)));
        }
        // FIXME: This needs to account for filter outsets: webkit.org/b/293553.
        repaintRectangle(repaintRect);
    }

    // Tell any potential compositing layers that the image needs updating.
    contentChanged(ContentChangeType::Image);
}

void RenderImage::notifyFinished(CachedResource& newImage, const NetworkLoadMetrics& metrics, LoadWillContinueInAnotherProcess loadWillContinueInAnotherProcess)
{
    if (renderTreeBeingDestroyed())
        return;

    invalidateBackgroundObscurationStatus();

    if (&newImage == cachedImage()) {
        // tell any potential compositing layers
        // that the image is done and they can reference it directly.
        contentChanged(ContentChangeType::Image);
    }

    if (RefPtr image = dynamicDowncast<HTMLImageElement>(element())) {
        // Margen: a document that is laid out without a page has no host to tell.
        if (RefPtr host = document().host())
            host->didFinishLoadingImageForElement(*image);
    }

    RenderReplaced::notifyFinished(newImage, metrics, loadWillContinueInAnotherProcess);
}

void RenderImage::setImageDevicePixelRatio(float factor)
{
    if (m_imageDevicePixelRatio == factor)
        return;

    m_imageDevicePixelRatio = factor;
    intrinsicSizeChanged();
}

bool RenderImage::isShowingMissingOrImageError() const
{
    return !imageResource().cachedImage() || imageResource().errorOccurred();
}

bool RenderImage::isShowingAltText() const
{
    return isShowingMissingOrImageError() && !m_altText.isEmpty();
}

bool RenderImage::isDimensionlessSVG() const
{
    RefPtr cachedImage = this->cachedImage();
    return cachedImage && cachedImage->imageIsDimensionless();
}

bool RenderImage::shouldDisplayBrokenImageIcon() const
{
    return imageResource().errorOccurred();
}

// Per CSSWG resolution, we should respect 0px inline sizes.
// See: https://github.com/w3c/csswg-drafts/issues/11236#issuecomment-2718502765
bool RenderImage::shouldRespectZeroIntrinsicWidth() const
{
    RefPtr cachedImage = this->cachedImage();
    if (!cachedImage)
        return false;
    if (!dimensionsOfUndrawnSVG())
        return cachedImage->imageIsSVG() && cachedImage->imageHasIntrinsicWidth();
    // Margen: an SVG image with a height of 0 and a ratio is 0 wide too, although it names no width.
    return cachedImage->imageHasIntrinsicWidth() || imageResource().imageSize(1.0f).isZero();
}

std::optional<RenderImage::SVGDimensions> RenderImage::dimensionsOfUndrawnSVG() const
{
    RefPtr cachedImage = this->cachedImage();
    if (!cachedImage || !cachedImage->hasImage() || cachedImage->isLoading() || cachedImage->errorOccurred() || cachedImage->imageIsSVG())
        return std::nullopt;
    float width = 0;
    float height = 0;
    FloatSize ratio;
    cachedImage->computeIntrinsicDimensions(width, height, ratio);
    // Every bitmap has both.
    if (width > 0 && height > 0)
        return std::nullopt;
    return SVGDimensions { { width, height }, ratio };
}

#if ENABLE(MULTI_REPRESENTATION_HEIC)
bool RenderImage::isMultiRepresentationHEIC() const
{
    RefPtr imageElement = dynamicDowncast<HTMLImageElement>(element());
    if (!imageElement)
        return false;

    return imageElement->isMultiRepresentationHEIC();
}
#endif

void RenderImage::areaElementFocusChanged(HTMLAreaElement* element)
{
    ASSERT_UNUSED(element, element->imageElement() == this->element());

    // It would be more efficient to only repaint the focus ring rectangle
    // for the passed-in area element. That would require adding functions
    // to the area element class.
    repaint();
}

LayoutUnit RenderImage::minimumReplacedHeight() const
{
    return imageResource().errorOccurred() ? intrinsicSize().height() : 0_lu;
}

RefPtr<HTMLMapElement> RenderImage::imageMap() const
{
    RefPtr imageElement = dynamicDowncast<HTMLImageElement>(element());
    return imageElement ? imageElement->associatedMapElement() : nullptr;
}

bool RenderImage::nodeAtPoint(const HitTestRequest& request, HitTestResult& result, const HitTestLocation& locationInContainer, const LayoutPoint& accumulatedOffset, HitTestAction hitTestAction)
{
    HitTestResult tempResult(result.hitTestLocation());
    bool inside = RenderReplaced::nodeAtPoint(request, tempResult, locationInContainer, accumulatedOffset, hitTestAction);

    if (tempResult.innerNode() && element()) {
        if (RefPtr map = imageMap()) {
            LayoutRect contentBox = contentBoxRect();
            float scaleFactor = 1 / style().usedZoom();
            LayoutPoint mapLocation = locationInContainer.point() - toLayoutSize(accumulatedOffset) - locationOffset() - toLayoutSize(contentBox.location());
            mapLocation.scale(scaleFactor);

            if (RefPtr area = map->mapMouseEvent(mapLocation, contentBox.size())) {
                tempResult.setInnerNode(area.get());
                tempResult.setURLElement(area.get());
                tempResult.setInnerNonSharedNode(protect(element()));
            }
        }
    }

    if (!inside && request.resultIsElementList())
        result.append(tempResult, request);
    if (inside)
        result = tempResult;
    return inside;
}

void RenderImage::updateAltText()
{
    if (!element())
        return;

    if (RefPtr input = dynamicDowncast<HTMLInputElement>(*element()))
        m_altText = input->altText();
    else if (RefPtr image = dynamicDowncast<HTMLImageElement>(*element()))
        m_altText = image->altText();

    if (m_altText.isNull()) {
        // We check isNull() and not isEmpty() because we don't want to override empty-string
        // alt text provided by either of the above branches.
        m_altText = style().content().altText();
    }
}

bool RenderImage::canHaveChildren() const
{
    return hasShadowContent();
}

bool RenderImage::shouldInvalidateContentWidths() const
{
    if (RenderReplaced::shouldInvalidateContentWidths())
        return true;
    return embeddedSVGRoot();
}

RenderReplaced* RenderImage::embeddedSVGRoot() const
{
    RefPtr cachedImage = this->cachedImage();
    RefPtr svgDocument = cachedImage ? cachedImage->imageSVGDocument() : nullptr;
    RefPtr rootElement = svgDocument ? DocumentSVG::rootElement(*svgDocument) : nullptr;
    return rootElement ? downcast<RenderReplaced>(rootElement->renderer()) : nullptr;
}

} // namespace WebCore
