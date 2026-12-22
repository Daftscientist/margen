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

// RenderSVGPath's paint half (G5 S1A and S2A): stroking a path, its zero length subpaths and its markers.
// These are RenderSVGPath member definitions moved here unchanged from rendering/svg/RenderSVGPath.cpp, which forwards to them through
// IntegratedSvgGeometryPaint (paint/g5/svg-geo/SvgGeometryPaintFamily.cpp), where each
// forwarded member is RenderSVGPath::<name>Implementation.

#include "config.h"
#include "RenderSVGPath.h"

#include <WebCore/SvgGeometryShared.h>
#include "PaintInfo.h"
#include "RenderObjectNode.h"

#include "Gradient.h"
#include "ReferencedSVGResources.h"
#include "RenderLayer.h"
#include "RenderSVGResourceMarkerInlines.h"
#include "RenderSVGShapeInlines.h"
#include "SVGElementTypeHelpers.h"
#include "SVGMarkerElement.h"
#include "SVGPathElement.h"
#include "SVGSubpathData.h"
#include "SVGVisitedRendererTracking.h"
#include "StyleComputedStyle+GettersInlines.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

static void useStrokeStyleToFill(GraphicsContext& context)
{
    if (RefPtr gradient = context.strokeGradient())
        context.setFillGradient(*gradient, context.strokeGradientSpaceTransform());
    else if (RefPtr pattern = context.strokePattern())
        context.setFillPattern(*pattern);
    else
        context.setFillColor(context.strokeColor());
}

void RenderSVGPath::strokeShapeImplementation(GraphicsContext& context) const
{
    if (style().stroke().isNone() || !style().strokeWidth().isPossiblyPositive())
        return;

    // This happens only if the layout was never been called for this element.
    if (!hasPath())
        return;

    RenderSVGShape::strokeShape(context);
    strokeZeroLengthSubpaths(context);
}

void RenderSVGPath::strokeZeroLengthSubpaths(GraphicsContext& context) const
{
    if (m_zeroLengthLinecapLocations.isEmpty())
        return;

    AffineTransform nonScalingTransform;
    if (hasNonScalingStroke())
        nonScalingTransform = nonScalingStrokeTransform();

    GraphicsContextStateSaver stateSaver(context, true);
    useStrokeStyleToFill(context);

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

void RenderSVGPath::drawMarkersImplementation(PaintInfo& paintInfo)
{
    if (m_markerPositions.isEmpty())
        return;

    static NeverDestroyed<SVGVisitedRendererTracking::VisitedSet> s_visitedSet;

    SVGVisitedRendererTracking recursionTracking(s_visitedSet);
    if (recursionTracking.isVisiting(*this))
        return;

    SVGVisitedRendererTracking::Scope recursionScope(recursionTracking, *this);

    CheckedPtr markerStart = svgMarkerStartResourceFromStyle();
    CheckedPtr markerMid = svgMarkerMidResourceFromStyle();
    CheckedPtr markerEnd = svgMarkerEndResourceFromStyle();
    if (!markerStart && !markerMid && !markerEnd)
        return;

    float strokeWidth = this->strokeWidthForMarkerUnits();
    for (auto& markerPosition : m_markerPositions) {
        if (auto* marker = markerForType(markerPosition.type, markerStart.get(), markerMid.get(), markerEnd.get()); marker && marker->hasLayer()) {
            auto& context = paintInfo.context();
            GraphicsContextStateSaver stateSaver(context);

            context.setLineDash(DashArray(), 0);
            auto contentTransform = marker->markerTransformation(markerPosition.origin, markerPosition.angle, strokeWidth);
            protect(marker->layer())->paintResourceLayerForSVG(context, contentTransform);
        }
    }
}

} // namespace WebCore
