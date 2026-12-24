/*
 * Copyright (C) 2006 Apple Inc. All rights reserved.
 * Copyright (C) 2009 Google, Inc.
 * Copyright (C) Research In Motion Limited 2010. All rights reserved. 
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

// LegacyRenderSVGForeignObject's layout half (G5 S1A and S2A): sizing and laying out the foreignObject box and its content.
// These are LegacyRenderSVGForeignObject member definitions moved here unchanged from rendering/svg/legacy/LegacyRenderSVGForeignObject.cpp, which forwards to them through
// IntegratedSvgGeometryLayout (layout/algorithms/g5/svg-geo/SvgGeometryLayoutFamily.cpp), where each
// forwarded member is LegacyRenderSVGForeignObject::<name>Implementation.

#include "config.h"
#include "LegacyRenderSVGForeignObject.h"

#include "GraphicsContext.h"
#include "HitTestResult.h"
#include "LayoutRepainter.h"
#include "LegacyRenderSVGResource.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderSVGBlockInlines.h"
#include "RenderView.h"
#include "SVGElementTypeHelpers.h"
#include "SVGForeignObjectElement.h"
#include "SVGRenderSupport.h"
#include "SVGRenderingContext.h"
#include "SVGResourcesCache.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "TransformState.h"
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

void LegacyRenderSVGForeignObject::updateLogicalWidthImplementation()
{
    auto logicalWidth = style().writingMode().isHorizontal() ? m_viewport.width() : m_viewport.height();
    setLogicalWidth(LayoutUnit { logicalWidth * style().usedZoom() });
}

RenderBox::LogicalExtentComputedValues LegacyRenderSVGForeignObject::computeLogicalHeightImplementation(LayoutUnit, LayoutUnit logicalTop) const
{
    auto logicalHeight = style().writingMode().isHorizontal() ? m_viewport.height() : m_viewport.width();
    return { LayoutUnit { logicalHeight * style().usedZoom() }, logicalTop, ComputedMarginValues() };
}

void LegacyRenderSVGForeignObject::layoutImplementation()
{
    StackStats::LayoutCheckPoint layoutCheckPoint;
    ASSERT(needsLayout());
    ASSERT(!view().frameView().layoutContext().isPaintOffsetCacheEnabled()); // LegacyRenderSVGRoot disables paint offset cache for the SVG rendering tree.

    LayoutRepainter repainter(*this, SVGRenderSupport::checkForSVGRepaintDuringLayout(*this));

    bool updateCachedBoundariesInParents = false;
    if (m_needsTransformUpdate) {
        m_localTransform = protect(foreignObjectElement())->animatedLocalTransform();
        m_needsTransformUpdate = false;
        updateCachedBoundariesInParents = true;
    }

    FloatRect oldViewport = m_viewport;

    // Cache viewport boundaries
    Ref foreignObjectElement = this->foreignObjectElement();
    SVGLengthContext lengthContext(foreignObjectElement.ptr());
    CheckedRef usedStyle = style();
    auto usedZoom = usedStyle->usedZoomForLength();
    FloatPoint viewportLocation(lengthContext.valueForLength(usedStyle->x(), usedZoom, SVGLengthMode::Width), lengthContext.valueForLength(usedStyle->y(), usedZoom, SVGLengthMode::Height));
    m_viewport = FloatRect(viewportLocation, FloatSize(std::max(0.0f, lengthContext.valueForLength(usedStyle->width(), usedZoom, SVGLengthMode::Width)), std::max(0.0f, lengthContext.valueForLength(usedStyle->height(), usedZoom, SVGLengthMode::Height))));
    if (!updateCachedBoundariesInParents)
        updateCachedBoundariesInParents = oldViewport != m_viewport;

    // Set box origin to the foreignObject x/y translation, so positioned objects in XHTML content get correct
    // positions. A regular RenderBoxModelObject would pull this information from Style::ComputedStyle - in SVG those
    // properties are ignored for non <svg> elements, so we mimic what happens when specifying them through CSS.
    setLocation(LayoutPoint(viewportLocation));

    bool layoutChanged = everHadLayout() && selfNeedsLayout();
    RenderBlock::layout();
    ASSERT(!needsLayout());

    // If our bounds changed, notify the parents.
    if (updateCachedBoundariesInParents) {
        if (CheckedPtr parent = this->parent())
            parent->invalidateCachedBoundaries();
    }

    // Invalidate all resources of this client if our layout changed.
    if (layoutChanged)
        SVGResourcesCache::clientLayoutChanged(*this);

    repainter.repaintAfterLayout();
}

} // namespace WebCore
