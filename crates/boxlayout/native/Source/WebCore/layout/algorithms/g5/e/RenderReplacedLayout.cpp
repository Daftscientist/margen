/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 * Copyright (C) 2000 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2004-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2018 Google Inc. All rights reserved.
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

// RenderReplaced's layout half (G5 E): the layout of a replaced box, its replaced width and height, aspect ratio and intrinsic widths.
// These are RenderReplaced member definitions moved here unchanged from rendering/RenderReplaced.cpp. The members it forwards are defined
// here as RenderReplaced::<name>Implementation and reached through IntegratedRenderReplacedLayout; the ones only layout code calls keep
// their names.
// The integrated layout family of E (IntegratedRenderReplacedLayout) is at the end of this file.

#include "config.h"
#include "RenderReplaced.h"

#include "BorderShape.h"
#include "DocumentMarkerController.h"
#include "ElementRuleCollector.h"
#include "FloatRoundedRect.h"
#include "GeometryUtilities.h"
#include "HTMLElement.h"
#include "HTMLImageElement.h"
#include "HTMLParserIdioms.h"
#include <WebCore/HighlightRegistry.h>
#include "InlineIteratorBox.h"
#include "InlineIteratorLineBoxInlines.h"
#include "LayoutRepainter.h"
#include "LegacyRenderSVGRoot.h"
#include "LineSelection.h"
#include "PositionedLayoutConstraints.h"
#include "RenderBlock.h"
#include "RenderBoxInlines.h"
#include "RenderChildIterator.h"
#include "RenderElementStyleInlines.h"
#include "RenderFlexibleBox.h"
#include "RenderFragmentedFlow.h"
#include "RenderHighlight.h"
#include "RenderImage.h"
#include "RenderLayer.h"
#include "RenderLayoutState.h"
#include "RenderObjectInlines.h"
#include "RenderSVGRoot.h"
#include "RenderView.h"
#include "RenderedDocumentMarker.h"
#include "SVGResources.h"
#include "SVGResourcesCache.h"
#include "Settings.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+InitialInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StylePrimitiveNumericTypes+EvaluationMinimum.h"
#include "VisiblePosition.h"
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/TypeCasts.h>
#include <WebCore/RenderReplacedStageClients.h>

namespace WebCore {

static bool shouldRepaintOnSizeChange(RenderReplaced& renderer)
{
#if ENABLE(VIDEO)
    if (auto* renderImage = dynamicDowncast<RenderImage>(renderer); renderImage && !is<RenderMedia>(*renderImage) && !renderImage->isShowingMissingOrImageError())
        return true;
#endif

    return false;
}

void RenderReplaced::layoutImplementation()
{
    StackStats::LayoutCheckPoint layoutCheckPoint;
    ASSERT(needsLayout());
    
    LayoutRepainter repainter(*this);

    LayoutRect oldContentRect = replacedContentRect();
    
    setBorderBoxHeight(minimumReplacedHeight());

    updateLogicalWidth();
    updateLogicalHeight();

    clearOverflow();
    addVisualEffectOverflow();
    updateLayerTransform();
    invalidateBackgroundObscurationStatus();
    repainter.repaintAfterLayout();
    clearNeedsLayout();

    if (replacedContentRect() != oldContentRect) {
        invalidateContentLogicalWidths();
        if (shouldRepaintOnSizeChange(*this))
            repaint();
    }
}

bool RenderReplaced::hasReplacedLogicalHeight() const
{
    if (style().logicalHeight().isAuto())
        return false;

    if (style().logicalHeight().isFixed())
        return true;

    if (style().logicalHeight().isPercentOrCalculated())
        return !hasAutoHeightOrContainingBlockWithAutoHeight();

    if (style().logicalHeight().isIntrinsic())
        return !style().aspectRatio().hasRatio();

    return isResolveableStretchSize(style().logicalHeight());
}

static bool isVideoWithDefaultObjectSize(const RenderReplaced* maybeVideo)
{
#if ENABLE(VIDEO)
    if (auto* video = dynamicDowncast<RenderVideo>(maybeVideo))
        return video->hasDefaultObjectSize();
    return false;
#else
    // Without media support no video ever says its size.
    return maybeVideo->isRenderVideo() && !maybeVideo->shouldApplySizeContainment();
#endif
}

static FloatSize computeIntrinsicSizeForRenderer(const RenderReplaced& replacedRenderer)
{
    ASSERT(!replacedRenderer.shouldApplySizeOrInlineSizeContainment());

    if (CheckedPtr svgRoot = replacedRenderer.embeddedSVGRoot()) {
        auto intrinsicSize = [&] {
            if (CheckedPtr root = dynamicDowncast<RenderSVGRoot>(*svgRoot))
                return root->computeIntrinsicSize();
            return downcast<LegacyRenderSVGRoot>(*svgRoot).computeIntrinsicSize();
        }();

        intrinsicSize.scale(replacedRenderer.style().usedZoom());
        if (CheckedPtr renderImage = dynamicDowncast<RenderImage>(replacedRenderer))
            intrinsicSize.scale(renderImage->imageDevicePixelRatio());
        if (!replacedRenderer.isHorizontalWritingMode())
            intrinsicSize = intrinsicSize.transposedSize();
        return intrinsicSize;
    }

    if (CheckedPtr renderImage = dynamicDowncast<RenderImage>(replacedRenderer)) {
        if (auto svg = renderImage->dimensionsOfUndrawnSVG()) {
            svg->size.scale(replacedRenderer.style().usedZoom() * renderImage->imageDevicePixelRatio());
            return replacedRenderer.isHorizontalWritingMode() ? svg->size : svg->size.transposedSize();
        }
        auto intrinsicSize = FloatSize { renderImage->intrinsicLogicalWidth(), renderImage->intrinsicLogicalHeight() };
        // Our intrinsicSize is empty if we're rendering generated images with relative width/height. Figure out the right intrinsic size to use.
        if (intrinsicSize.isEmpty() && (renderImage->imageResource().imageHasRelativeWidth() || renderImage->imageResource().imageHasRelativeHeight())) {
            CheckedPtr containingBlock = renderImage->isOutOfFlowPositioned() ? renderImage->container() : renderImage->containingBlock();
            if (CheckedPtr renderBox = dynamicDowncast<RenderBox>(containingBlock)) {
                intrinsicSize.setWidth(renderBox->contentBoxLogicalWidth());
                intrinsicSize.setHeight(renderBox->availableLogicalHeight(AvailableLogicalHeightType::IncludeMarginBorderPadding));
            }
        }
        return intrinsicSize;
    }

    if (CheckedPtr renderWidget =dynamicDowncast<RenderWidget>(replacedRenderer))
        return { replacedRenderer.intrinsicLogicalWidth(), replacedRenderer.intrinsicLogicalHeight() };

    if (CheckedPtr svgRoot = dynamicDowncast<RenderSVGRoot>(replacedRenderer))
        return svgRoot->computeIntrinsicSize();

    if (CheckedPtr legacySVGRoot = dynamicDowncast<LegacyRenderSVGRoot>(replacedRenderer))
        return legacySVGRoot->computeIntrinsicSize();

    return { replacedRenderer.intrinsicLogicalWidth(), replacedRenderer.intrinsicLogicalHeight() };
}

void RenderReplaced::computeIntrinsicSizesConstrainedByTransferredMinMaxSizes(FloatSize& intrinsicSize, FloatSize& intrinsicRatio) const
{
    if (shouldApplySizeOrInlineSizeContainment()) {
        intrinsicSize = FloatSize { intrinsicLogicalWidth(), intrinsicLogicalHeight() };
        intrinsicRatio = RenderReplaced::preferredAspectRatioAsSize();
    } else {
        intrinsicSize = computeIntrinsicSizeForRenderer(*this);
        intrinsicRatio = preferredAspectRatioAsSize();

        auto sizeToCache = isHorizontalWritingMode() ? intrinsicSize : intrinsicSize.transposedSize();
        if (embeddedSVGRoot() && isRenderWidget()) {
            if (!sizeToCache.width())
                sizeToCache.setWidth(cDefaultWidth);
            if (!sizeToCache.height())
                sizeToCache.setHeight(cDefaultHeight);
            m_intrinsicSize = LayoutSize(sizeToCache);
        } else if (!intrinsicRatio.isEmpty() && !intrinsicSize.isZero())
            m_intrinsicSize = LayoutSize(sizeToCache);

        // Apply object-view-box: use view box dimensions as the element's effective natural size.
        // intrinsicSize here is in logical coordinates; convert to physical for resolvedObjectViewBox,
        // then convert the result back to logical.
        if (!intrinsicSize.isEmpty() && !style().objectViewBox().isNone()) {
            auto physicalSize = isHorizontalWritingMode() ? intrinsicSize : intrinsicSize.transposedSize();
            if (auto viewBox = resolvedObjectViewBox(physicalSize)) {
                auto logicalViewBoxSize = isHorizontalWritingMode() ? viewBox->size() : viewBox->size().transposedSize();
                intrinsicSize = logicalViewBoxSize;
                // An explicit, non-auto aspect-ratio always wins, but "auto <ratio>" (e.g. from the
                // width/height content attribute presentational hint) must defer to the intrinsic
                // ratio, matching preferredAspectRatioAsSize()'s use of isRatio() below.
                if (!style().aspectRatio().isRatio())
                    intrinsicRatio = logicalViewBoxSize;
            }
        }
    }

    // Now constrain the intrinsic size along each axis according to minimum and maximum width/heights along the
    // opposite axis. So for example a maximum width that shrinks our width will result in the height we compute here
    // having to shrink in order to preserve the aspect ratio. Because we compute these values independently along
    // each axis, the final returned size may in fact not preserve the aspect ratio.
    auto& style = this->style();
    auto computedLogicalHeight = style.logicalHeight();
    bool logicalHeightBehavesAsAuto = computedLogicalHeight.isAuto() || (computedLogicalHeight.isPercentOrCalculated() && !percentageLogicalHeightIsResolvable()) || isUnresolveableStretchSize(computedLogicalHeight);
    if (!intrinsicRatio.isZero() && style.logicalWidth().isAuto() && logicalHeightBehavesAsAuto) {
        auto removeBorderAndPaddingFromMinMaxSizes = [](LayoutUnit& minSize, LayoutUnit &maxSize, LayoutUnit borderAndPadding) {
            minSize = std::max(0_lu, minSize - borderAndPadding);
            maxSize = std::max(0_lu, maxSize - borderAndPadding);
        };

        auto [minLogicalWidth, maxLogicalWidth] = computeMinMaxLogicalWidthFromAspectRatio();
        removeBorderAndPaddingFromMinMaxSizes(minLogicalWidth, maxLogicalWidth, borderAndPaddingLogicalWidth());

        auto [minLogicalHeight, maxLogicalHeight] = computeMinMaxLogicalHeightFromAspectRatio();
        removeBorderAndPaddingFromMinMaxSizes(minLogicalHeight, maxLogicalHeight, borderAndPaddingLogicalHeight());

        // Only apply min-constraints upward when the dimension is actually intrinsic (non-zero).
        // Max-constraints can always be applied since they only shrink values.
        LayoutUnit width = LayoutUnit::fromFloatRound(intrinsicSize.width());
        if (width > 0)
            width = std::max(width, minLogicalWidth);
        intrinsicSize.setWidth(std::min(width, maxLogicalWidth));

        LayoutUnit height = LayoutUnit::fromFloatRound(intrinsicSize.height());
        if (height > 0)
            height = std::max(height, minLogicalHeight);
        intrinsicSize.setHeight(std::min(height, maxLogicalHeight));
    }
}

std::optional<double> RenderReplaced::preferredAspectRatioImplementation() const
{
    return preferredAspectRatioAsSize().aspectRatioDouble();
}

FloatSize RenderReplaced::preferredAspectRatioAsSizeImplementation() const
{
    auto intrinsicSize = FloatSize { intrinsicLogicalWidth(), intrinsicLogicalHeight() };
    auto preferredAspectRatio = FloatSize { };

    if (style().aspectRatio().hasRatio()) {
        preferredAspectRatio = FloatSize::narrowPrecision(style().aspectRatioLogicalWidth().value, style().aspectRatioLogicalHeight().value);
        if (style().aspectRatio().isRatio() || isVideoWithDefaultObjectSize(this))
            return preferredAspectRatio;
    }
    // Figure out if we need to compute an intrinsic ratio.
    if (!RenderBox::hasIntrinsicAspectRatio() && !isRenderOrLegacyRenderSVGRoot())
        return preferredAspectRatio;

    // After supporting contain-intrinsic-size, the intrinsicSize of size containment is not always empty.
    if (intrinsicSize.isEmpty() || shouldApplySizeContainment())
        return preferredAspectRatio;

    return intrinsicSize;
}

LayoutUnit RenderReplaced::computeConstrainedLogicalWidth() const
{
    // The aforementioned 'constraint equation' used for block-level, non-replaced
    // elements in normal flow:
    // 'margin-left' + 'border-left-width' + 'padding-left' + 'width' +
    // 'padding-right' + 'border-right-width' + 'margin-right' = width of
    // containing block
    // see https://www.w3.org/TR/CSS22/visudet.html#blockwidth
    LayoutUnit logicalWidth;
    if (isOutOfFlowPositioned()) {
        // For absolutely positioned elements with both left and right set,
        // the available width is constrained by those values.
        auto& logicalLeft = style().logicalLeft();
        auto& logicalRight = style().logicalRight();
        auto containerWidth = containingBlock()->paddingBoxLogicalWidth();

        if (!logicalLeft.isAuto() && !logicalRight.isAuto()) {
            auto left = Style::evaluate<LayoutUnit>(logicalLeft, containerWidth, style().usedZoomForLength());
            auto right = Style::evaluate<LayoutUnit>(logicalRight, containerWidth, style().usedZoomForLength());
            logicalWidth = containerWidth - left - right;
        } else
            logicalWidth = containerWidth;
    } else
        logicalWidth = containingBlock()->contentBoxLogicalWidth();

    // This solves above equation for 'width' (== logicalWidth).
    auto marginStart = Style::evaluateMinimum<LayoutUnit>(style().marginStart(), logicalWidth, style().usedZoomForLength());
    auto marginEnd = Style::evaluateMinimum<LayoutUnit>(style().marginEnd(), logicalWidth, style().usedZoomForLength());

    return std::max(0_lu, (logicalWidth - (marginStart + marginEnd + borderLeft() + borderRight() + paddingLeft() + paddingRight())));
}

static inline LayoutUnit NODELETE resolveWidthForRatio(LayoutUnit borderAndPaddingLogicalHeight, LayoutUnit borderAndPaddingLogicalWidth, LayoutUnit logicalHeight, double aspectRatio, BoxSizing boxSizing)
{
    if (boxSizing == BoxSizing::BorderBox)
        return LayoutUnit((logicalHeight + borderAndPaddingLogicalHeight) * aspectRatio) - borderAndPaddingLogicalWidth;
    return LayoutUnit(logicalHeight * aspectRatio);
}

static bool isUndrawnSVG(const RenderReplaced& renderer)
{
    CheckedPtr renderImage = dynamicDowncast<RenderImage>(renderer);
    return renderImage && renderImage->dimensionsOfUndrawnSVG();
}

static inline bool hasIntrinsicSize(const RenderReplaced& renderer, const RenderReplaced* svgRoot, bool hasIntrinsicWidth, bool hasIntrinsicHeight)
{
    return (hasIntrinsicWidth && hasIntrinsicHeight) || ((hasIntrinsicWidth || hasIntrinsicHeight) && (svgRoot || isUndrawnSVG(renderer)));
}

LayoutUnit RenderReplaced::computeReplacedLogicalWidthImplementation(IsComputingIntrinsicSize isComputingIntrinsicSize) const
{
    auto& style = this->style();
    if (style.logicalWidth().isSpecified())
        return computeReplacedLogicalWidthRespectingMinMaxWidth(computeReplacedLogicalWidthUsing(style.logicalWidth()), isComputingIntrinsicSize);
    if (style.logicalWidth().isIntrinsicOrStretch())
        return computeReplacedLogicalWidthRespectingMinMaxWidth(computeReplacedLogicalWidthUsing(style.logicalWidth()), isComputingIntrinsicSize);

    // 10.3.2 Inline, replaced elements: http://www.w3.org/TR/CSS21/visudet.html#inline-replaced-width
    FloatSize intrinsicRatio;
    FloatSize constrainedSize;
    computeIntrinsicSizesConstrainedByTransferredMinMaxSizes(constrainedSize, intrinsicRatio);

    if (style.logicalWidth().isAuto()) {
        bool computedHeightIsAuto = style.logicalHeight().isAuto();
        bool hasIntrinsicWidth = constrainedSize.width() > 0 || (!constrainedSize.width() && shouldRespectZeroIntrinsicWidth()) || shouldApplySizeOrInlineSizeContainment();
        bool hasIntrinsicHeight = constrainedSize.height() > 0 || shouldApplySizeContainment();

        // For flex or grid items where the logical height has been overriden then we should use that size to compute the replaced width as long as the flex or
        // grid item has an intrinsic size. It is possible (indeed, common) for an SVG graphic to have an intrinsic aspect ratio but not to have an intrinsic
        // width or height. There are also elements with intrinsic sizes but without intrinsic ratio (like an iframe).
        if (auto overridingLogicalHeight = (!intrinsicRatio.isEmpty() && (isFlexItem() || isGridItem()) && hasIntrinsicSize(*this, embeddedSVGRoot(), hasIntrinsicWidth, hasIntrinsicHeight) ? this->overridingBorderBoxLogicalHeight() : std::nullopt))
            return computeReplacedLogicalWidthRespectingMinMaxWidth(contentBoxLogicalHeight(*overridingLogicalHeight) * intrinsicRatio.aspectRatioDouble(), isComputingIntrinsicSize);

        // If 'height' and 'width' both have computed values of 'auto' and the element also has an intrinsic width, then that intrinsic width is the used value of 'width'.
        if (computedHeightIsAuto && hasIntrinsicWidth)
            return computeReplacedLogicalWidthRespectingMinMaxWidth(constrainedSize.width(), isComputingIntrinsicSize);

        if (!intrinsicRatio.isEmpty()) {
            // If 'height' and 'width' both have computed values of 'auto' and the element has no intrinsic width, but does have an intrinsic height and intrinsic ratio;
            // or if 'width' has a computed value of 'auto', 'height' has some other computed value, and the element does have an intrinsic ratio; then the used value
            // of 'width' is: (used height) * (intrinsic ratio)
            if (!computedHeightIsAuto || (!hasIntrinsicWidth && hasIntrinsicHeight)) {
                auto estimatedUsedWidth = [&] {
                    if (hasIntrinsicWidth)
                        return LayoutUnit(constrainedSize.width());

                    if (isComputingIntrinsicSize == IsComputingIntrinsicSize::Yes)
                        return computeReplacedLogicalWidthRespectingMinMaxWidth(0_lu, IsComputingIntrinsicSize::Yes);

                    auto constrainedLogicalWidth = computeConstrainedLogicalWidth();
                    return computeReplacedLogicalWidthRespectingMinMaxWidth(constrainedLogicalWidth, IsComputingIntrinsicSize::No);
                }();

                LayoutUnit logicalHeight = computeReplacedLogicalHeight(std::optional<LayoutUnit>(estimatedUsedWidth));
                auto boxSizing = style.aspectRatio().hasRatio() ? style.boxSizingForAspectRatio() : BoxSizing::ContentBox;
                return computeReplacedLogicalWidthRespectingMinMaxWidth(resolveWidthForRatio(borderAndPaddingLogicalHeight(), borderAndPaddingLogicalWidth(), logicalHeight, intrinsicRatio.aspectRatioDouble(), boxSizing), isComputingIntrinsicSize);
            }

            // If 'height' and 'width' both have computed values of 'auto' and the
            // element has an intrinsic ratio but no intrinsic height or width, then
            // the used value of 'width' is undefined in CSS 2.1. However, it is
            // suggested that, if the containing block's width does not itself depend
            // on the replaced element's width, then the used value of 'width' is
            // calculated from the constraint equation used for block-level,
            // non-replaced elements in normal flow.
            if (computedHeightIsAuto && !hasIntrinsicWidth && !hasIntrinsicHeight) {
                bool isFlexItemComputingBaseSize = isFlexItem() && downcast<RenderFlexibleBox>(parent())->isComputingFlexBaseSizes();
                if (isComputingIntrinsicSize == IsComputingIntrinsicSize::Yes && !isFlexItemComputingBaseSize) {
                    // When there's a min/max-height and an intrinsic ratio, the preferred width
                    // should reflect the transferred size constraints from the opposite axis.
                    auto [transferredMin, transferredMax] = computeMinMaxLogicalWidthFromAspectRatio();
                    return computeReplacedLogicalWidthRespectingMinMaxWidth(std::clamp(0_lu, transferredMin, transferredMax), IsComputingIntrinsicSize::Yes);
                }

                auto constrainedLogicalWidth = computeConstrainedLogicalWidth();
                auto [transferredMinLogicalWidth, transferredMaxLogicalWidth] = computeMinMaxLogicalWidthFromAspectRatio();
                ASSERT(transferredMinLogicalWidth <= transferredMaxLogicalWidth);
                constrainedLogicalWidth = std::clamp(constrainedLogicalWidth, transferredMinLogicalWidth, transferredMaxLogicalWidth);

                // For absolutely positioned elements with both insets set, don't let max-width intrinsic
                // keywords constrain the width.
                auto& style = this->style();
                if (isOutOfFlowPositioned() && !style.logicalLeft().isAuto() && !style.logicalRight().isAuto()) {
                    // Still respect min-width, but ignore max-width if it's an intrinsic keyword.
                    auto& logicalMinWidth = style.logicalMinWidth();
                    auto minLogicalWidth = logicalMinWidth.isIntrinsic() ? 0_lu : computeReplacedLogicalWidthUsing(logicalMinWidth);
                    return std::max(minLogicalWidth, constrainedLogicalWidth);
                }

                return computeReplacedLogicalWidthRespectingMinMaxWidth(constrainedLogicalWidth, IsComputingIntrinsicSize::No);
            }
        }

        // Otherwise, if 'width' has a computed value of 'auto', and the element has an intrinsic width, then that intrinsic width is the used value of 'width'.
        if (hasIntrinsicWidth)
            return computeReplacedLogicalWidthRespectingMinMaxWidth(constrainedSize.width(), isComputingIntrinsicSize);

        // Otherwise, if 'width' has a computed value of 'auto', but none of the conditions above are met, then the used value of 'width' becomes 300px. If 300px is too
        // wide to fit the device, UAs should use the width of the largest rectangle that has a 2:1 ratio and fits the device instead.
        // Note: We fall through and instead return intrinsicLogicalWidth() here - to preserve existing WebKit behavior, which might or might not be correct, or desired.
        // Changing this to return cDefaultWidth, will affect lots of test results. Eg. some tests assume that a blank <img> tag (which implies width/height=auto)
        // has no intrinsic size, which is wrong per CSS 2.1, but matches our behavior since a long time.
    }

    return computeReplacedLogicalWidthRespectingMinMaxWidth(intrinsicLogicalWidth(), isComputingIntrinsicSize);
}

LayoutUnit RenderReplaced::computeReplacedLogicalHeightImplementation(std::optional<LayoutUnit> estimatedUsedWidth) const
{
    // 10.5 Content height: the 'height' property: http://www.w3.org/TR/CSS21/visudet.html#propdef-height
    if (hasReplacedLogicalHeight())
        return computeReplacedLogicalHeightRespectingMinMaxHeight(computeReplacedLogicalHeightUsing(style().logicalHeight()));

    // 10.6.2 Inline, replaced elements: http://www.w3.org/TR/CSS21/visudet.html#inline-replaced-height
    FloatSize intrinsicRatio;
    FloatSize constrainedSize;
    computeIntrinsicSizesConstrainedByTransferredMinMaxSizes(constrainedSize, intrinsicRatio);

    bool widthIsAuto = style().logicalWidth().isAuto();
    bool hasIntrinsicWidth = constrainedSize.width() > 0 || (!constrainedSize.width() && shouldRespectZeroIntrinsicWidth()) || shouldApplySizeOrInlineSizeContainment();
    bool hasIntrinsicHeight = constrainedSize.height() > 0 || shouldApplySizeContainment();

    // See computeReplacedLogicalHeight() for a similar check for heights.
    if (auto overridinglogicalWidth = (!intrinsicRatio.isEmpty() && (isFlexItem() || isGridItem()) && hasIntrinsicSize(*this, embeddedSVGRoot(), hasIntrinsicWidth, hasIntrinsicHeight) ? overridingBorderBoxLogicalWidth() : std::nullopt))
        return computeReplacedLogicalHeightRespectingMinMaxHeight(contentBoxLogicalWidth(*overridinglogicalWidth) * intrinsicRatio.transposedSize().aspectRatioDouble());

    // If 'height' and 'width' both have computed values of 'auto' and the element also has an intrinsic height, then that intrinsic height is the used value of 'height'.
    // Margen: a ratio given with 'aspect-ratio' (without 'auto') wins over the image's own. Its intrinsic width stays, and the height below
    // follows from it. WebKit kept both intrinsic sizes, unless a minimum or maximum size had already applied the ratio.
    // An image that did not load keeps the size of its icon and alternative text.
    CheckedPtr renderImage = dynamicDowncast<RenderImage>(*this);
    bool heightFollowsFromWidth = style().aspectRatio().isRatio() && hasIntrinsicWidth && !intrinsicRatio.isEmpty() && !(renderImage && renderImage->shouldDisplayBrokenImageIcon());
    if (widthIsAuto && hasIntrinsicHeight && !heightFollowsFromWidth)
        return computeReplacedLogicalHeightRespectingMinMaxHeight(constrainedSize.height());

    // Otherwise, if 'height' has a computed value of 'auto', and the element has an intrinsic ratio then the used value of 'height' is:
    // (used width) / (intrinsic ratio)
    if (!intrinsicRatio.isEmpty()) {
        LayoutUnit usedWidth = estimatedUsedWidth ? estimatedUsedWidth.value() : contentBoxLogicalWidth();
        BoxSizing boxSizing = BoxSizing::ContentBox;
        if (style().aspectRatio().hasRatio())
            boxSizing = style().boxSizingForAspectRatio();
        return computeReplacedLogicalHeightRespectingMinMaxHeight(resolveHeightForRatio(borderAndPaddingLogicalWidth(), borderAndPaddingLogicalHeight(), usedWidth, intrinsicRatio.transposedSize().aspectRatioDouble(), boxSizing));
    }

    // Otherwise, if 'height' has a computed value of 'auto', and the element has an intrinsic height, then that intrinsic height is the used value of 'height'.
    if (hasIntrinsicHeight)
        return computeReplacedLogicalHeightRespectingMinMaxHeight(constrainedSize.height());

    // Otherwise, if 'height' has a computed value of 'auto', but none of the conditions above are met, then the used value of 'height' must be set to the height
    // of the largest rectangle that has a 2:1 ratio, has a height not greater than 150px, and has a width not greater than the device width.
    return computeReplacedLogicalHeightRespectingMinMaxHeight(intrinsicLogicalHeight());
}

std::pair<LayoutUnit, LayoutUnit> RenderReplaced::computeIntrinsicLogicalWidthsImplementation() const
{
    auto maxLogicalWidth = intrinsicLogicalWidth();
    return { maxLogicalWidth, maxLogicalWidth };
}

std::pair<LayoutUnit, LayoutUnit> RenderReplaced::computeIntrinsicKeywordLogicalWidthsImplementation() const
{
    if (hasIntrinsicAspectRatio() && !style().logicalHeight().isAuto()) {
        if (auto fixedHeight = style().logicalHeight().tryFixed()) {
            auto heightDerivedWidth = LayoutUnit { fixedHeight->resolveZoom(style().usedZoomForLength()) * preferredAspectRatioAsSize().aspectRatioDouble() };
            return { heightDerivedWidth, heightDerivedWidth };
        }
    }
    return RenderBox::computeIntrinsicKeywordLogicalWidths();
}

std::pair<LayoutUnit, LayoutUnit> RenderReplaced::computeAspectRatioAdjustedIntrinsicLogicalWidths() const
{
    auto [minLogicalWidth, maxLogicalWidth] = computeIntrinsicLogicalWidths();

    if (!hasIntrinsicAspectRatio())
        return { minLogicalWidth, maxLogicalWidth };

    auto& style = this->style();
    auto computedAspectRatio = preferredAspectRatioAsSize().aspectRatioDouble();
    auto computedIntrinsicLogicalWidth = minLogicalWidth;

    if (auto fixedLogicalHeight = style.logicalHeight().tryFixed())
        computedIntrinsicLogicalWidth = LayoutUnit { fixedLogicalHeight->resolveZoom(style.usedZoomForLength()) * computedAspectRatio };

    if (auto fixedLogicalMaxHeight = style.logicalMaxHeight().tryFixed())
        computedIntrinsicLogicalWidth = std::min(computedIntrinsicLogicalWidth, LayoutUnit { fixedLogicalMaxHeight->resolveZoom(style.usedZoomForLength()) * computedAspectRatio });

    if (auto fixedLogicalMinHeight = style.logicalMinHeight().tryFixed())
        computedIntrinsicLogicalWidth = std::max(computedIntrinsicLogicalWidth, LayoutUnit { fixedLogicalMinHeight->resolveZoom(style.usedZoomForLength()) * computedAspectRatio });

    return { computedIntrinsicLogicalWidth, computedIntrinsicLogicalWidth };
}

void RenderReplaced::computeIntrinsicLogicalWidthContributionsImplementation()
{
    ASSERT(hasInvalidContentLogicalWidths());

    // We cannot resolve any percent logical width here as the available logical
    // width may not be set on our containing block. The stretch keyword depends on
    // it too, and behaves as auto while it is indefinite.
    if (style().logicalWidth().isPercentOrCalculated() || style().logicalWidth().isStretch())
        std::tie(m_minContentLogicalWidthContribution, m_maxContentLogicalWidthContribution) = computeAspectRatioAdjustedIntrinsicLogicalWidths();
    else {
        m_maxContentLogicalWidthContribution = computeReplacedLogicalWidth(IsComputingIntrinsicSize::Yes);
        m_minContentLogicalWidthContribution = m_maxContentLogicalWidthContribution;
        if (preferredAspectRatio() && !style().logicalWidth().isFixed())
            applyTransferredMinMaxSizesFromAspectRatio(m_minContentLogicalWidthContribution, m_maxContentLogicalWidthContribution);
    }

    auto& styleToUse = style();
    if (styleToUse.logicalWidth().isPercentOrCalculated() || styleToUse.logicalMaxWidth().isPercentOrCalculated())
        m_minContentLogicalWidthContribution = 0_lu;

    auto applyExplicitMinMaxWidthConstraints = [&] {
        if (shouldIgnoreLogicalMinMaxWidthSizes())
            return;

        // Apply max-width before min-width so that min-width wins when min > max, matching
        // CSS 2.1 §10.4 and RenderBox::constrainIntrinsicLogicalWidthsByMinMax().
        if (auto fixedLogicalMaxWidth = styleToUse.logicalMaxWidth().tryFixed()) {
            auto maxWidth = adjustContentBoxLogicalWidthForBoxSizing(*fixedLogicalMaxWidth);
            m_maxContentLogicalWidthContribution = std::min(m_maxContentLogicalWidthContribution, maxWidth);
            m_minContentLogicalWidthContribution = std::min(m_minContentLogicalWidthContribution, maxWidth);
        }

        if (auto fixedLogicalMinWidth = styleToUse.logicalMinWidth().tryFixed()) {
            auto minWidth = adjustContentBoxLogicalWidthForBoxSizing(*fixedLogicalMinWidth);
            m_maxContentLogicalWidthContribution = std::max(m_maxContentLogicalWidthContribution, minWidth);
            m_minContentLogicalWidthContribution = std::max(m_minContentLogicalWidthContribution, minWidth);
        }
    };

    applyExplicitMinMaxWidthConstraints();
    auto borderAndPadding = borderAndPaddingLogicalWidth();
    m_minContentLogicalWidthContribution += borderAndPadding;
    m_maxContentLogicalWidthContribution += borderAndPadding;

    clearContentLogicalWidthsInvalidation();
}

void RenderReplaced::layoutShadowContentImplementation(const LayoutSize& oldSize)
{
    for (auto& renderBox : childrenOfType<RenderBox>(*this)) {
        auto newSize = contentBoxRect().size();

        if (is<RenderImage>(this)) {
            bool childNeedsLayout = renderBox.needsLayout();
            // If the region chain has changed we also need to relayout the children to update the region box info.
            // FIXME: We can do better once we compute region box info for RenderReplaced, not only for RenderBlock.
            if (CheckedPtr fragmentedFlow = enclosingFragmentedFlow(); fragmentedFlow && !childNeedsLayout) {
                if (fragmentedFlow->pageLogicalSizeChanged())
                    childNeedsLayout = true;
            }

            if (newSize == oldSize && !childNeedsLayout)
                continue;
        }

        // When calling layout() on a child node, a parent must either push a LayoutStateMaintainer, or
        // instantiate LayoutStateDisabler. Since using a LayoutStateMaintainer is slightly more efficient,
        // and this method might be called many times per second during video playback, use a LayoutStateMaintainer:
        LayoutStateMaintainer statePusher(*this, locationOffset(), isTransformed() || hasReflection() || writingMode().isBlockFlipped());
        renderBox.setLocation(LayoutPoint(borderLeft(), borderTop()) + LayoutSize(paddingLeft(), paddingTop()));

        auto usedZoom = renderBox.style().usedZoomForLength();
        renderBox.mutableStyle().setHeight(Style::PreferredSize::Fixed { newSize.height() / usedZoom.value });
        renderBox.mutableStyle().setWidth(Style::PreferredSize::Fixed { newSize.width() / usedZoom.value });

        renderBox.setNeedsLayout(MarkingBehavior::MarkOnlyThis);
        renderBox.layout();
    }

    clearChildNeedsLayout();
}

void RenderReplaced::computeReplacedOutOfFlowPositionedLogicalWidth(LogicalExtentComputedValues& computedValues) const
{
    PositionedLayoutConstraints inlineConstraints(*this, LogicalBoxAxis::Inline);
    inlineConstraints.computeInsets();

    if (style().logicalWidth().isStretch()) {
        auto stretchedContent = inlineConstraints.availableContentSpace();
        computedValues.extent = computeReplacedLogicalWidthRespectingMinMaxWidth(stretchedContent) + borderAndPaddingLogicalWidth();
    } else {
        // NOTE: This value of width is final in that the min/max width calculations
        // are dealt with in computeReplacedWidth(). This means that the steps to produce
        // correct max/min in the non-replaced version, are not necessary.
        computedValues.extent = computeReplacedLogicalWidth() + borderAndPaddingLogicalWidth();
    }

    inlineConstraints.resolvePosition(computedValues);
    inlineConstraints.fixupLogicalLeftPosition(computedValues);
}

void RenderReplaced::computeReplacedOutOfFlowPositionedLogicalHeight(LogicalExtentComputedValues& computedValues) const
{
    PositionedLayoutConstraints blockConstraints(*this, LogicalBoxAxis::Block);
    blockConstraints.computeInsets();

    if (style().logicalHeight().isStretch()) {
        auto stretchedContent = blockConstraints.availableContentSpace();
        computedValues.extent = computeReplacedLogicalHeightRespectingMinMaxHeight(stretchedContent) + borderAndPaddingLogicalHeight();
    } else {
        // NOTE: This value of height is final in that the min/max height calculations
        // are dealt with in computeReplacedHeight(). This means that the steps to produce
        // correct max/min in the non-replaced version, are not necessary.
        computedValues.extent = computeReplacedLogicalHeight() + borderAndPaddingLogicalHeight();
    }

    blockConstraints.resolvePosition(computedValues);
    blockConstraints.adjustLogicalTopWithLogicalHeightIfNeeded(computedValues);
}

LayoutUnit RenderReplaced::computeReplacedLogicalWidthRespectingMinMaxWidth(LayoutUnit logicalWidth, IsComputingIntrinsicSize isComputingIntrinsicSize) const
{
    if (shouldIgnoreLogicalMinMaxWidthSizes())
        return logicalWidth;

    auto& logicalMinWidth = style().logicalMinWidth();
    auto& logicalMaxWidth = style().logicalMaxWidth();
    bool useLogicalWidthForMinWidth = (isComputingIntrinsicSize == IsComputingIntrinsicSize::Yes && logicalMinWidth.isPercentOrCalculated());
    bool useLogicalWidthForMaxWidth = (isComputingIntrinsicSize == IsComputingIntrinsicSize::Yes && logicalMaxWidth.isPercentOrCalculated()) || logicalMaxWidth.isNone();
    auto minLogicalWidth =  useLogicalWidthForMinWidth ? logicalWidth : computeReplacedLogicalWidthUsing(logicalMinWidth);
    auto maxLogicalWidth =  useLogicalWidthForMaxWidth ? logicalWidth : computeReplacedLogicalWidthUsing(logicalMaxWidth);
    return std::max(minLogicalWidth, std::min(logicalWidth, maxLogicalWidth));
}

template<typename SizeType>
LayoutUnit RenderReplaced::computeReplacedLogicalWidthUsing(const SizeType& logicalWidth) const
{
    auto calculateContainerWidth = [&] {
        if (isOutOfFlowPositioned()) {
            PositionedLayoutConstraints constraints(*this, LogicalBoxAxis::Inline);
            return constraints.containingSize();
        }
        if (isHorizontalWritingMode() == containingBlock()->isHorizontalWritingMode())
            return containingBlockLogicalWidthForContent();
        return perpendicularContainingBlockLogicalHeight();
    };

    auto percentageOrCalc = [&](Style::IsPercentageOrCalc auto const& logicalWidth) {
        // FIXME: Handle cases when containing block width is calculated or viewport percent.
        // https://bugs.webkit.org/show_bug.cgi?id=91071
        if (auto containerWidth = calculateContainerWidth(); containerWidth > 0 || (!containerWidth && (containingBlock()->style().logicalWidth().isSpecified()))) {
            if constexpr (Style::IsPercentage<std::decay_t<decltype(logicalWidth)>>)
                return adjustContentBoxLogicalWidthForBoxSizing(Style::evaluate<LayoutUnit>(logicalWidth, containerWidth));
            else
                return adjustContentBoxLogicalWidthForBoxSizing(Style::evaluate<LayoutUnit>(logicalWidth, containerWidth, style().usedZoomForLength()));
        }
        return 0_lu;
    };

    auto content = [&](const auto& keyword, const auto& availableLogicalWidth) {
        // FIXME: Handle cases when containing block width is calculated or viewport percent.
        // https://bugs.webkit.org/show_bug.cgi?id=91071
        return computeSizingKeywordLogicalWidthUsing(keyword, availableLogicalWidth, borderAndPaddingLogicalWidth()) - borderAndPaddingLogicalWidth();
    };

    return WTF::switchOn(logicalWidth,
        [&](const typename SizeType::Fixed& fixedLogicalWidth) -> LayoutUnit {
            return adjustContentBoxLogicalWidthForBoxSizing(fixedLogicalWidth);
        },
        [&](const typename SizeType::Percentage& percentageLogicalWidth) -> LayoutUnit {
            return percentageOrCalc(percentageLogicalWidth);
        },
        [&](const typename SizeType::Calc& calculatedLogicalWidth) -> LayoutUnit {
            return percentageOrCalc(calculatedLogicalWidth);
        },
        [&](const CSS::Keyword::FitContent& keyword) -> LayoutUnit {
            return content(keyword, calculateContainerWidth());
        },
        [&](const CSS::Keyword::Stretch&) -> LayoutUnit {
            auto availableWidth = calculateContainerWidth();
            auto borderAndPadding = borderAndPaddingLogicalWidth();
            LayoutUnit marginStart;
            LayoutUnit marginEnd;
            auto logicalWidthResult = fillAvailableMeasure(availableWidth, marginStart, marginEnd);
            // Block-level replaced elements need to shrink their stretch size to account for float
            // intrusion. Inline replaced elements don't avoid floats this way — they flow alongside
            // them. The legacy -webkit-fill-available branch below intentionally skips this shrink
            // to preserve its pre-stretch-keyword behavior.
            if (!isInline()) {
                ASSERT(containingBlock());
                if (CheckedRef containingBlock = *this->containingBlock(); containingBlock->containsFloats()) {
                    LayoutUnit logicalHeight;
                    if (auto height = computeContentLogicalHeight(style().logicalHeight(), std::nullopt))
                        logicalHeight = *height + borderAndPaddingLogicalHeight();
                    logicalWidthResult = std::min(logicalWidthResult, shrinkLogicalWidthToAvoidFloats(marginStart, marginEnd, containingBlock, logicalHeight));
                }
            }
            return std::max(borderAndPadding, logicalWidthResult) - borderAndPadding;
        },
        [&](const CSS::Keyword::WebkitFillAvailable&) -> LayoutUnit {
            // Legacy -webkit-fill-available preserves pre-stretch-keyword behavior:
            // simple fill of available measure, no float-intrusion shrink.
            auto borderAndPadding = borderAndPaddingLogicalWidth();
            return std::max(borderAndPadding, fillAvailableMeasure(calculateContainerWidth())) - borderAndPadding;
        },
        [&](const CSS::Keyword::MinContent& keyword) -> LayoutUnit {
            // min-content/max-content don't need the availableLogicalWidth argument.
            return content(keyword, 0_lu);
        },
        [&](const CSS::Keyword::MaxContent& keyword) -> LayoutUnit {
            // min-content/max-content don't need the availableLogicalWidth argument.
            return content(keyword, 0_lu);
        },
        [&](const CSS::Keyword::Intrinsic&) -> LayoutUnit {
            return intrinsicLogicalWidth();
        },
        [&](const CSS::Keyword::MinIntrinsic&) -> LayoutUnit {
            return intrinsicLogicalWidth();
        },
        [&](const CSS::Keyword::Auto&) -> LayoutUnit {
            if constexpr (std::same_as<SizeType, Style::MinimumSize>)
                return 0_lu;
            else
                return intrinsicLogicalWidth();
        },
        [&](const CSS::Keyword::None&) -> LayoutUnit {
            return intrinsicLogicalWidth();
        }
    );
}

bool RenderReplaced::replacedMinMaxLogicalHeightComputesAsNone(const auto& logicalHeight, const auto& initialLogicalHeight) const
{
    if (logicalHeight == initialLogicalHeight)
        return true;

    if (isGridItem() && logicalHeight.isPercentOrCalculated()) {
        if (auto gridAreaContentLogicalHeight = this->gridAreaContentLogicalHeight())
            return !*gridAreaContentLogicalHeight;
    }

    // stretch with an indefinite containing block behaves as the initial
    // value (0 for min-height, none for max-height), so treat it as none
    // here to prevent the stretch value from being resolved.
    if (isUnresolveableStretchSize(logicalHeight))
        return true;

    // Make sure % min-height and % max-height resolve to none if the containing block has auto height.
    // Note that the "height" case for replaced elements was handled by hasReplacedLogicalHeight, which is why
    // min and max-height are the only ones handled here.
    if (CheckedPtr containingBlock = containingBlockForAutoHeightDetection(logicalHeight))
        return containingBlock->hasAutoHeightOrContainingBlockWithAutoHeight();
    return false;
}

bool RenderReplaced::replacedMinLogicalHeightComputesAsNone() const
{
    return replacedMinMaxLogicalHeightComputesAsNone(style().logicalMinHeight(), Style::ComputedStyle::initialMinHeight());
}

bool RenderReplaced::replacedMaxLogicalHeightComputesAsNone() const
{
    return replacedMinMaxLogicalHeightComputesAsNone(style().logicalMaxHeight(), Style::ComputedStyle::initialMaxHeight());
}

LayoutUnit RenderReplaced::computeReplacedLogicalHeightRespectingMinMaxHeight(LayoutUnit logicalHeight) const
{
    if (shouldIgnoreLogicalMinMaxHeightSizes())
        return logicalHeight;

    LayoutUnit minLogicalHeight;
    if (!replacedMinLogicalHeightComputesAsNone())
        minLogicalHeight = computeReplacedLogicalHeightUsing(style().logicalMinHeight());
    LayoutUnit maxLogicalHeight = logicalHeight;
    if (!replacedMaxLogicalHeightComputesAsNone())
        maxLogicalHeight = computeReplacedLogicalHeightUsing(style().logicalMaxHeight());
    return std::max(minLogicalHeight, std::min(logicalHeight, maxLogicalHeight));
}

template<typename SizeType>
LayoutUnit RenderReplaced::computeReplacedLogicalHeightUsingGeneric(const SizeType& logicalHeight) const
{
#if ASSERT_ENABLED
    // This function should get called with Style::MinimumSize/Style::MaximumSize only if replaced[Min|Max]LogicalHeightComputesAsNone
    // returns false, otherwise we should not try to compute those values as they may be incorrect. The caller should make sure this
    // condition holds before calling this function
    if constexpr (std::same_as<SizeType, Style::MinimumSize>)
        ASSERT(!replacedMinLogicalHeightComputesAsNone());
    else if constexpr (std::same_as<SizeType, Style::MaximumSize>)
        ASSERT(!replacedMaxLogicalHeightComputesAsNone());
#endif

    auto percentageOrCalculated = [&](Style::IsPercentageOrCalc auto const& logicalHeight) {
        auto* container = isOutOfFlowPositioned() ? this->container() : containingBlock();
        while (container && container->shouldSkipForPercentageResolution()) {
            // Stop at rendering context root.
            if (is<RenderView>(*container))
                break;
            container = container->containingBlock();
        }
        bool hasPerpendicularContainingBlock = container->isHorizontalWritingMode() != isHorizontalWritingMode();
        std::optional<LayoutUnit> stretchedHeight;
        if (auto* block = dynamicDowncast<RenderBlock>(container)) {
            block->addPercentHeightDescendant(*const_cast<RenderReplaced*>(this));
            if (auto usedFlexItemOverridingLogicalHeightForPercentageResolutionForFlex = (block->isFlexItem() ? downcast<RenderFlexibleBox>(block->parent())->usedFlexItemOverridingLogicalHeightForPercentageResolution(*block) : std::nullopt))
                stretchedHeight = block->contentBoxLogicalHeight(*usedFlexItemOverridingLogicalHeightForPercentageResolutionForFlex);
            else if (auto usedChildOverridingLogicalHeightForGrid = (block->isGridItem() && !hasPerpendicularContainingBlock ? block->overridingBorderBoxLogicalHeight() : std::nullopt))
                stretchedHeight = block->contentBoxLogicalHeight(*usedChildOverridingLogicalHeightForGrid);
        }

        // FIXME: This calculation is not patched for block-flow yet.
        // https://bugs.webkit.org/show_bug.cgi?id=46500
        if (container->isOutOfFlowPositioned()
            && container->style().height().isAuto()
            && !(container->style().top().isAuto() || container->style().bottom().isAuto())) {
            auto& block = downcast<RenderBlock>(*container);
            auto computedValues = block.computeLogicalHeight(block.logicalHeight(), 0);
            LayoutUnit borderPaddingAdjustment = isOutOfFlowPositioned() ? block.borderLogicalHeight() : block.borderAndPaddingLogicalHeight();
            LayoutUnit newContentHeight = computedValues.extent - block.scrollbarLogicalHeight() - borderPaddingAdjustment;

            if constexpr (Style::IsPercentage<std::decay_t<decltype(logicalHeight)>>)
                return adjustContentBoxLogicalHeightForBoxSizing(Style::evaluate<LayoutUnit>(logicalHeight, newContentHeight));
            else
                return adjustContentBoxLogicalHeightForBoxSizing(Style::evaluate<LayoutUnit>(logicalHeight, newContentHeight, style().usedZoomForLength()));
        }

        LayoutUnit availableHeight;
        if (isOutOfFlowPositioned()) {
            PositionedLayoutConstraints constraints(*this, LogicalBoxAxis::Block);
            availableHeight = constraints.containingSize();
        } else if (auto gridAreaLogicalHeight = isGridItem() ? this->gridAreaContentLogicalHeight() : std::nullopt; gridAreaLogicalHeight && *gridAreaLogicalHeight)
            availableHeight = gridAreaLogicalHeight->value();
        else if (stretchedHeight)
            availableHeight = stretchedHeight.value();
        else {
            availableHeight = hasPerpendicularContainingBlock ? containingBlockLogicalWidthForContent() : containingBlockLogicalHeightForContent(AvailableLogicalHeightType::IncludeMarginBorderPadding);
            // It is necessary to use the border-box to match WinIE's broken
            // box model. This is essential for sizing inside
            // table cells using percentage heights.
            // FIXME: This needs to be made block-flow-aware. If the cell and image are perpendicular block-flows, this isn't right.
            // https://bugs.webkit.org/show_bug.cgi?id=46997
            while (container && !is<RenderView>(*container)
                && (container->style().logicalHeight().isAuto() || container->style().logicalHeight().isPercentOrCalculated())) {
                if (container->isRenderTableCell()) {
                    // Don't let table cells squeeze percent-height replaced elements
                    // <http://bugs.webkit.org/show_bug.cgi?id=15359>
                    availableHeight = std::max(availableHeight, intrinsicLogicalHeight());
                    if constexpr (Style::IsPercentage<std::decay_t<decltype(logicalHeight)>>)
                        return Style::evaluate<LayoutUnit>(logicalHeight, availableHeight - borderAndPaddingLogicalHeight());
                    else
                        return Style::evaluate<LayoutUnit>(logicalHeight, availableHeight - borderAndPaddingLogicalHeight(), style().usedZoomForLength());
                }
                downcast<RenderBlock>(*container).addPercentHeightDescendant(const_cast<RenderReplaced&>(*this));
                container = container->containingBlock();
            }
        }

        if constexpr (Style::IsPercentage<std::decay_t<decltype(logicalHeight)>>)
            return adjustContentBoxLogicalHeightForBoxSizing(Style::evaluate<LayoutUnit>(logicalHeight, availableHeight));
        else
            return adjustContentBoxLogicalHeightForBoxSizing(Style::evaluate<LayoutUnit>(logicalHeight, availableHeight, style().usedZoomForLength()));
    };

    auto content = [&] {
        return adjustContentBoxLogicalHeightForBoxSizing(computeSizingKeywordLogicalContentHeightUsing(logicalHeight, intrinsicLogicalHeight(), borderAndPaddingLogicalHeight()));
    };

    return WTF::switchOn(logicalHeight,
        [&](const typename SizeType::Fixed& fixedLogicalHeight) -> LayoutUnit {
            return adjustContentBoxLogicalHeightForBoxSizing(LayoutUnit { fixedLogicalHeight.resolveZoom(style().usedZoomForLength()) });
        },
        [&](const typename SizeType::Percentage& percentageLogicalHeight) -> LayoutUnit {
            return percentageOrCalculated(percentageLogicalHeight);
        },
        [&](const typename SizeType::Calc& calculatedLogicalHeight) -> LayoutUnit {
            return percentageOrCalculated(calculatedLogicalHeight);
        },
        [&](const CSS::Keyword::FitContent&) -> LayoutUnit {
            return content();
        },
        [&](const CSS::Keyword::Stretch&) -> LayoutUnit {
            // stretch with indefinite containing block falls back to intrinsic height for replaced elements.
            if (auto result = computeSizingKeywordLogicalContentHeightUsing(logicalHeight, intrinsicLogicalHeight(), borderAndPaddingLogicalHeight()))
                return *result;
            return intrinsicLogicalHeight();
        },
        [&](const CSS::Keyword::WebkitFillAvailable&) -> LayoutUnit {
            // Legacy -webkit-fill-available preserves pre-stretch-keyword behavior:
            // resolve as content via the underlying availableLogicalHeight walk-up; no
            // intrinsic-height fallback when the containing block is indefinite.
            return content();
        },
        [&](const CSS::Keyword::MinContent&) -> LayoutUnit {
            return content();
        },
        [&](const CSS::Keyword::MaxContent&) -> LayoutUnit {
            return content();
        },
        [&](const CSS::Keyword::Intrinsic&) -> LayoutUnit {
            return intrinsicLogicalHeight();
        },
        [&](const CSS::Keyword::MinIntrinsic&) -> LayoutUnit {
            return intrinsicLogicalHeight();
        },
        [&](const CSS::Keyword::Auto&) -> LayoutUnit  {
            if constexpr (std::same_as<SizeType, Style::MinimumSize>)
                return adjustContentBoxLogicalHeightForBoxSizing(LayoutUnit { 0 });
            else
                return intrinsicLogicalHeight();
        },
        [&](const CSS::Keyword::None&) -> LayoutUnit  {
            return intrinsicLogicalHeight();
        }
    );
}

LayoutUnit RenderReplaced::computeReplacedLogicalHeightUsing(const Style::PreferredSize& logicalHeight) const
{
    return computeReplacedLogicalHeightUsingGeneric(logicalHeight);
}

LayoutUnit RenderReplaced::computeReplacedLogicalHeightUsing(const Style::MinimumSize& logicalHeight) const
{
    return computeReplacedLogicalHeightUsingGeneric(logicalHeight);
}

LayoutUnit RenderReplaced::computeReplacedLogicalHeightUsing(const Style::MaximumSize& logicalHeight) const
{
    return computeReplacedLogicalHeightUsingGeneric(logicalHeight);
}

// The integrated layout family of E: each operation runs the original body.
class IntegratedRenderReplacedLayout final : public RenderReplacedLayoutClient, public RefCounted<IntegratedRenderReplacedLayout> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the renderers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    void layout(RenderReplaced& renderer) final { renderer.layoutImplementation(); }
    std::optional<double> preferredAspectRatio(const RenderReplaced& renderer) final { return renderer.preferredAspectRatioImplementation(); }
    FloatSize preferredAspectRatioAsSize(const RenderReplaced& renderer) final { return renderer.preferredAspectRatioAsSizeImplementation(); }
    LayoutUnit computeReplacedLogicalWidth(const RenderReplaced& renderer, IsComputingIntrinsicSize isComputingIntrinsicSize) final { return renderer.computeReplacedLogicalWidthImplementation(isComputingIntrinsicSize); }
    LayoutUnit computeReplacedLogicalHeight(const RenderReplaced& renderer, std::optional<LayoutUnit> estimatedUsedWidth) final { return renderer.computeReplacedLogicalHeightImplementation(estimatedUsedWidth); }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderReplaced& renderer) final { return renderer.computeIntrinsicLogicalWidthsImplementation(); }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicKeywordLogicalWidths(const RenderReplaced& renderer) final { return renderer.computeIntrinsicKeywordLogicalWidthsImplementation(); }
    void computeIntrinsicLogicalWidthContributions(RenderReplaced& renderer) final { renderer.computeIntrinsicLogicalWidthContributionsImplementation(); }
    void layoutShadowContent(RenderReplaced& renderer, const LayoutSize& oldSize) final { renderer.layoutShadowContentImplementation(oldSize); }

    LayoutUnit computeReplacedLogicalWidth(const RenderImage& renderer, IsComputingIntrinsicSize isComputingIntrinsicSize) final { return renderer.computeReplacedLogicalWidthImplementation(isComputingIntrinsicSize); }
    LayoutUnit computeReplacedLogicalHeight(const RenderImage& renderer, std::optional<LayoutUnit> estimatedUsedWidth) final { return renderer.computeReplacedLogicalHeightImplementation(estimatedUsedWidth); }
    void layout(RenderImage& renderer) final { renderer.layoutImplementation(); }
    FloatSize preferredAspectRatioAsSize(const RenderImage& renderer) final { return renderer.preferredAspectRatioAsSizeImplementation(); }

    void layout(RenderWidget& renderer) final { renderer.layoutImplementation(); }
    FloatSize preferredAspectRatioAsSize(const RenderWidget& renderer) final { return renderer.preferredAspectRatioAsSizeImplementation(); }

    void layout(RenderReplica& renderer) final { renderer.layoutImplementation(); }
    void computeIntrinsicLogicalWidthContributions(RenderReplica& renderer) final { renderer.computeIntrinsicLogicalWidthContributionsImplementation(); }
};

void installRenderReplacedLayoutFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderReplacedLayoutClient>(adoptRef(*new IntegratedRenderReplacedLayout), RenderStageKind::Layout) == RenderStageStatus::Ok);
}

} // namespace WebCore
