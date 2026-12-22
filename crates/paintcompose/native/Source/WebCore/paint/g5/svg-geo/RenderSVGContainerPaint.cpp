/*
 * Copyright (C) 2004, 2005, 2007 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) 2004, 2005, 2007, 2008 Rob Buis <buis@kde.org>
 * Copyright (C) 2007 Eric Seidel <eric@webkit.org>
 * Copyright (C) 2009 Google, Inc. All rights reserved.
 * Copyright (C) 2009 Dirk Schulze <krit@webkit.org>
 * Copyright (C) 2020, 2021, 2022 Igalia S.L.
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

// RenderSVGContainer's paint half (G5 S1A and S2A): painting a container and its children in document order.
// These are RenderSVGContainer member definitions moved here unchanged from rendering/svg/RenderSVGContainer.cpp, which forwards to them through
// IntegratedSvgGeometryPaint (paint/g5/svg-geo/SvgGeometryPaintFamily.cpp), where each
// forwarded member is RenderSVGContainer::<name>Implementation.

#include "config.h"
#include "RenderSVGContainer.h"

#include "GraphicsContext.h"
#include "HitTestRequest.h"
#include "HitTestResult.h"
#include "LayoutRepainter.h"
#include "PaintInfo.h"
#include "RenderElementStyleInlines.h"
#include "RenderIterator.h"
#include "RenderLayer.h"
#include "RenderTreeBuilder.h"
#include "RenderView.h"
#include "SVGContainerLayout.h"
#include "SVGLayerTransformUpdater.h"
#include "SVGRenderSupport.h"
#include "SVGVisitedRendererTracking.h"
#include <wtf/SetForScope.h>
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

void RenderSVGContainer::paintImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    if (paintInfo.phase != PaintPhase::EventRegion && paintInfo.context().paintingDisabled())
        return;

    static constexpr OptionSet<PaintPhase> relevantPaintPhases { PaintPhase::Foreground, PaintPhase::ClippingMask, PaintPhase::Mask, PaintPhase::Outline, PaintPhase::SelfOutline, PaintPhase::EventRegion };
    if (!relevantPaintPhases.contains(paintInfo.phase))
        return;

    if (!paintInfo.shouldPaintWithinRoot(*this))
        return;

    if (style().display() == Style::DisplayType::None)
        return;

    // Children can override with "visibility: visible", per SVG spec.
    if (paintInfo.phase != PaintPhase::Foreground && style().usedVisibility() == Visibility::Hidden)
        return;

    if (paintInfo.phase == PaintPhase::ClippingMask) {
        paintSVGClippingMask(paintInfo, objectBoundingBox());
        return;
    }

    auto adjustedPaintOffset = paintOffset + currentSVGLayoutLocation();
    if (paintInfo.phase == PaintPhase::Mask) {
        paintSVGMask(paintInfo, adjustedPaintOffset);
        return;
    }

    auto visualOverflowRect = visualOverflowRectEquivalent();
    visualOverflowRect.moveBy(adjustedPaintOffset);
    if (!visualOverflowRect.intersects(paintInfo.rect))
        return;

    if (paintInfo.phase == PaintPhase::Outline || paintInfo.phase == PaintPhase::SelfOutline) {
        // Children's outlines are painted per-child during the Foreground phase, so later
        // DOM siblings paint on top of earlier siblings' outlines.
        paintSVGOutline(paintInfo, adjustedPaintOffset);
        return;
    }

    ASSERT(paintInfo.phase == PaintPhase::Foreground || paintInfo.phase == PaintPhase::EventRegion);

    // With a self-painting layer, children are painted by paintChildrenInDOMOrderForSVG().
    if (hasSelfPaintingLayer())
        return;

    PaintInfo childPaintInfo(paintInfo);
    GraphicsContextStateSaver stateSaver(childPaintInfo.context());

    // For layer-backed containers, clipping is handled by RenderLayer::calculateClipRects().
    if (isRenderSVGViewportContainer() && SVGRenderSupport::isOverflowHidden(*this))
        childPaintInfo.context().clip(FloatRect(overflowClipRect(adjustedPaintOffset)));

    childPaintInfo.updateSubtreePaintRootForChildren(this);
    for (CheckedRef child : childrenOfType<RenderElement>(*this)) {
        if (child->hasSelfPaintingLayer())
            continue;

        child->paint(childPaintInfo, adjustedPaintOffset);

        if (paintInfo.phase == PaintPhase::Foreground) {
            // Paint each child's outline immediately so later DOM siblings paint on top of it.
            PaintInfo outlinePaintInfo(childPaintInfo);
            outlinePaintInfo.phase = PaintPhase::Outline;
            child->paint(outlinePaintInfo, adjustedPaintOffset);
        }
    }
}

} // namespace WebCore
