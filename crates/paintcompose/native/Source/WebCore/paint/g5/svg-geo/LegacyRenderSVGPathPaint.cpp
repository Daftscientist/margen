/*
 * Copyright (C) 2004, 2005, 2007 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) 2004, 2005, 2008 Rob Buis <buis@kde.org>
 * Copyright (C) 2005, 2007 Eric Seidel <eric@webkit.org>
 * Copyright (C) 2009 Google, Inc.
 * Copyright (C) 2009 Dirk Schulze <krit@webkit.org>
 * Copyright (C) Research In Motion Limited 2010. All rights reserved.
 * Copyright (C) 2009 Jeff Schiller <codedread@gmail.com>
 * Copyright (C) 2011 Renata Hodovan <reni@webkit.org>
 * Copyright (C) 2011 University of Szeged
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

// LegacyRenderSVGPath's paint half (G5 S1A and S2A): stroking a path, its zero length subpaths and its markers.
// These are LegacyRenderSVGPath member definitions moved here unchanged from rendering/svg/legacy/LegacyRenderSVGPath.cpp, which forwards to them through
// IntegratedSvgGeometryPaint (paint/g5/svg-geo/SvgGeometryPaintFamily.cpp), where each
// forwarded member is LegacyRenderSVGPath::<name>Implementation.

#include "config.h"
#include "LegacyRenderSVGPath.h"

#include <WebCore/SvgGeometryShared.h>

#include "Gradient.h"
#include "LegacyRenderSVGShapeInlines.h"
#include "PaintInfo.h"
#include "SVGElementTypeHelpers.h"
#include "SVGPathElement.h"
#include "SVGResources.h"
#include "SVGResourcesCache.h"
#include "SVGSubpathData.h"
#include "StyleComputedStyle+GettersInlines.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

static void legacyUseStrokeStyleToFill(GraphicsContext& context)
{
    if (RefPtr gradient = context.strokeGradient())
        context.setFillGradient(*gradient, context.strokeGradientSpaceTransform());
    else if (RefPtr pattern = context.strokePattern())
        context.setFillPattern(*pattern);
    else
        context.setFillColor(context.strokeColor());
}

void LegacyRenderSVGPath::strokeShapeImplementation(GraphicsContext& context) const
{
    if (style().stroke().isNone() || !style().strokeWidth().isPossiblyPositive())
        return;

    // This happens only if the layout was never been called for this element.
    if (!hasPath())
        return;

    LegacyRenderSVGShape::strokeShape(context);
    strokeZeroLengthSubpaths(context);
}

void LegacyRenderSVGPath::strokeZeroLengthSubpaths(GraphicsContext& context) const
{
    if (m_zeroLengthLinecapLocations.isEmpty())
        return;

    AffineTransform nonScalingTransform;
    if (hasNonScalingStroke())
        nonScalingTransform = nonScalingStrokeTransform();

    GraphicsContextStateSaver stateSaver(context, true);
    legacyUseStrokeStyleToFill(context);

    float strokeWidth = this->strokeWidth();
    bool isSquareCap = style().capStyle() == LineCap::Square;
    for (auto& linecapLocation : m_zeroLengthLinecapLocations) {
        // The linecap location is path geometry, not stroke geometry. So when
        // vector-effect: non-scaling-stroke is in effect, the transform must be
        // applied to the position where the cap is drawn -- not to the generated
        // cap shape, which would otherwise be distorted by the transform.
        auto position = hasNonScalingStroke() ? nonScalingTransform.mapPoint(linecapLocation) : linecapLocation;
        auto subpathRect = zeroLengthSubpathRect(position, strokeWidth);
        if (isSquareCap)
            context.fillRect(subpathRect);
        else
            context.fillEllipse(subpathRect);
    }
}

void LegacyRenderSVGPath::drawMarkersImplementation(PaintInfo& paintInfo)
{
    if (m_markerPositions.isEmpty())
        return;

    auto* resources = SVGResourcesCache::cachedResourcesForRenderer(*this);
    if (!resources)
        return;

    LegacyRenderSVGResourceMarker* markerStart = resources->markerStart();
    LegacyRenderSVGResourceMarker* markerMid = resources->markerMid();
    LegacyRenderSVGResourceMarker* markerEnd = resources->markerEnd();
    if (!markerStart && !markerMid && !markerEnd)
        return;

    float strokeWidth = this->strokeWidthForMarkerUnits();
    unsigned size = m_markerPositions.size();
    for (unsigned i = 0; i < size; ++i) {
        if (auto* marker = markerForType(m_markerPositions[i].type, markerStart, markerMid, markerEnd)) {
            auto& context = paintInfo.context();
            GraphicsContextStateSaver stateSaver(context);

            context.setLineDash(DashArray(), 0);
            marker->draw(paintInfo, marker->markerTransformation(m_markerPositions[i].origin, m_markerPositions[i].angle, strokeWidth));
        }
    }
}

} // namespace WebCore
