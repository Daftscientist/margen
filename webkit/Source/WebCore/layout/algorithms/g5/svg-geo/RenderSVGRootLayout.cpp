/*
 * Copyright (C) 2004, 2005, 2007 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) 2004, 2005, 2007, 2008, 2009 Rob Buis <buis@kde.org>
 * Copyright (C) 2007 Eric Seidel <eric@webkit.org>
 * Copyright (C) 2009-2023 Google, Inc.
 * Copyright (C) Research In Motion Limited 2011. All rights reserved.
 * Copyright (C) 2020, 2021, 2022, 2023, 2024 Igalia S.L.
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

// RenderSVGRoot's layout half (G5 S1A and S2A): the used size of the root element and the layout of its content.
// These are RenderSVGRoot member definitions moved here unchanged from rendering/svg/RenderSVGRoot.cpp, which forwards to them through
// IntegratedSvgGeometryLayout (layout/algorithms/g5/svg-geo/SvgGeometryLayoutFamily.cpp), where each
// forwarded member is RenderSVGRoot::<name>Implementation.

#include "config.h"
#include "RenderSVGRoot.h"

#include <WebCore/SvgGeometryShared.h>

#include "BorderShape.h"
#include "DocumentHost.h"
#include "FrameViewHost.h"
#include "GraphicsContext.h"
#include "HitTestResult.h"
#include "LayoutRepainter.h"
#include "LocalFrameViewBase.h"
#include "RenderBoxInlines.h"
#include "RenderChildIterator.h"
#include "RenderElementStyleInlines.h"
#include "RenderFragmentedFlow.h"
#include "RenderInline.h"
#include "RenderIterator.h"
#include "RenderLayerScrollableArea.h"
#include "RenderLayoutState.h"
#include "RenderObjectInlines.h"
#include "RenderSVGText.h"
#include "RenderSVGViewportContainer.h"
#include "RenderTreeBuilder.h"
#include "RenderView.h"
#include "SVGContainerLayout.h"
#include "SVGElementTypeHelpers.h"
#include "SVGLayerTransformUpdater.h"
#include "SVGSVGElement.h"
#include "SVGViewSpec.h"
#include "TransformState.h"
#include "VisibleRectContext.h"
#include <wtf/SetForScope.h>
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

bool RenderSVGRoot::updateLayoutSizeIfNeeded()
{
    auto previousSize = borderBoxSize();
    updateLogicalWidth();
    updateLogicalHeight();
    return selfNeedsLayout() || previousSize != borderBoxSize();
}

LayoutUnit RenderSVGRoot::computeReplacedLogicalWidthImplementation(IsComputingIntrinsicSize isComputingIntrinsicSize) const
{
    // When we're embedded through SVGImage (border-image/background-image/<html:img>/...) we're forced to resize to a specific size.
    if (!m_containerSize.isEmpty())
        return m_containerSize.width();

    if (isEmbeddedThroughFrameContainingSVGDocument())
        return containingBlock()->contentBoxLogicalWidth();

    // For intrinsic sizing keywords (e.g. max-content), when the SVG has no intrinsic width
    // but has an intrinsic ratio (from viewBox), compute the width using the default height
    // and the aspect ratio.
    if (style().logicalWidth().isIntrinsic()) {
        Ref element = svgSVGElement();
        if (!element->hasIntrinsicWidth()) {
            FloatSize viewBoxSize = element->currentViewBoxRect().size();
            if (!viewBoxSize.isEmpty()) {
                float height = element->hasIntrinsicHeight() ? element->intrinsicHeight() : svgRootDefaultHeight;
                double ratio = viewBoxSize.width() / viewBoxSize.height();
                return computeReplacedLogicalWidthRespectingMinMaxWidth(LayoutUnit(height * ratio), isComputingIntrinsicSize);
            }
        }
    }

    // Standalone SVG / SVG embedded via SVGImage (background-image/border-image/etc) / Inline SVG.
    auto result = RenderReplaced::computeReplacedLogicalWidth(isComputingIntrinsicSize);
    if (protect(svgSVGElement())->hasIntrinsicWidth())
        return result;

    // Percentage units are not scaled, Length(100, %) resolves to 100% of the unzoomed RenderView content size.
    // However for SVGs purposes we need to always include zoom in the RenderSVGRoot boundaries.
    if (isDocumentElementRenderer())
        result *= style().usedZoom();
    return result;
}

LayoutUnit RenderSVGRoot::computeReplacedLogicalHeightImplementation(std::optional<LayoutUnit> estimatedUsedWidth) const
{
    // When we're embedded through SVGImage (border-image/background-image/<html:img>/...) we're forced to resize to a specific size.
    if (!m_containerSize.isEmpty())
        return m_containerSize.height();

    if (isEmbeddedThroughFrameContainingSVGDocument())
        return containingBlock()->availableLogicalHeight(AvailableLogicalHeightType::IncludeMarginBorderPadding);

    // For intrinsic sizing keywords (e.g. max-content), when the SVG has no intrinsic height
    // but has an intrinsic ratio (from viewBox), compute the height from the used width and the
    // aspect ratio.
    if (style().logicalHeight().isIntrinsic()) {
        Ref element = svgSVGElement();
        if (!element->hasIntrinsicHeight()) {
            FloatSize viewBoxSize = element->currentViewBoxRect().size();
            if (!viewBoxSize.isEmpty()) {
                float width = element->hasIntrinsicWidth() ? element->intrinsicWidth() : (estimatedUsedWidth ? estimatedUsedWidth.value() : contentBoxLogicalWidth()).toFloat();
                double ratio = viewBoxSize.height() / viewBoxSize.width();
                return computeReplacedLogicalHeightRespectingMinMaxHeight(LayoutUnit(width * ratio));
            }
        }
    }

    // Standalone SVG / SVG embedded via SVGImage (background-image/border-image/etc) / Inline SVG.
    auto result = RenderReplaced::computeReplacedLogicalHeight(estimatedUsedWidth);
    if (protect(svgSVGElement())->hasIntrinsicHeight())
        return result;

    // Percentage units are not scaled, Length(100, %) resolves to 100% of the unzoomed RenderView content size.
    // However for SVGs purposes we need to always include zoom in the RenderSVGRoot boundaries.
    if (isDocumentElementRenderer())
        result *= style().usedZoom();
    return result;
}

void RenderSVGRoot::layoutImplementation()
{
    SetForScope change(m_inLayout, true);
    StackStats::LayoutCheckPoint layoutCheckPoint;
    ASSERT(needsLayout());

    // Drop the cached viewport size before any in-layout length/transform resolution reads it, so a
    // resize-triggered relayout recomputes against the new content box rather than a stale value.
    svgSVGElement().invalidateCachedViewportSizeExcludingZoom();

    // Arbitrary affine transforms are incompatible with RenderLayoutState.
    LayoutStateDisabler layoutStateDisabler(view().frameView().layoutContext());

    LayoutRepainter repainter(*this);

    // Update layer transform before laying out children (SVG needs access to the transform matrices during layout for on-screen text font-size calculations).
    // Eventually re-update if the transform reference box, relevant for transform-origin, has changed during layout.
    //
    // FIXME: LBSE should not repeat the same mistake -- remove the on-screen text font-size hacks that predate the modern solutions to this.
    {
        ASSERT(!m_isLayoutSizeChanged);
        SetForScope trackLayoutSizeChanges(m_isLayoutSizeChanged, updateLayoutSizeIfNeeded());

        ASSERT(!m_didTransformToRootUpdate);
        SVGLayerTransformUpdater transformUpdater(*this);
        SetForScope trackTransformChanges(m_didTransformToRootUpdate, transformUpdater.layerTransformChanged());
        layoutChildren();
    }

    clearOverflow();
    if (!shouldApplyViewportClip())
        addVisualOverflow(visualOverflowRectEquivalent());
    addVisualEffectOverflow();

    invalidateBackgroundObscurationStatus();

    // The viewport size (content box) is finalized - flush the cached value now so post-layout
    // transform/length resolution recomputes it once instead of repeating the same computation
    // whenver the view port size is queried.
    svgSVGElement().invalidateCachedViewportSizeExcludingZoom();

    repainter.repaintAfterLayout();
    clearNeedsLayout();
}

void RenderSVGRoot::layoutChildren()
{
    SVGContainerLayout containerLayout(*this);
    containerLayout.layoutChildren(selfNeedsLayout());

    SVGBoundingBoxComputation boundingBoxComputation(*this);
    // The transform-dependent bounding boxes (objectBoundingBox / strokeBoundingBox) are
    // recomputed lazily on demand in updateSVGTransformDependentBoundingBoxesIfNeeded(); layout
    // only needs the without-transform box below for currentSVGLayoutRect, so just mark them
    // dirty instead of paying a full subtree walk that is usually never read before the next layout.
    m_transformDependentBoundingBoxesDirty = true;
    m_strokeBoundingBox = std::nullopt;
    m_cachedVisualOverflowRect = std::nullopt;

    constexpr auto objectBoundingBoxDecorationWithoutTransformations = SVGBoundingBoxComputation::objectBoundingBoxDecoration | SVGBoundingBoxComputation::DecorationOption::IgnoreTransformations;
    m_objectBoundingBoxWithoutTransformations = boundingBoxComputation.computeDecoratedBoundingBox(objectBoundingBoxDecorationWithoutTransformations);

    containerLayout.positionChildrenRelativeToContainer();
}

} // namespace WebCore
