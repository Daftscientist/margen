/*
 * Copyright (C) 2012 Google, Inc.
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY UNIVERSITY OF SZEGED ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL UNIVERSITY OF SZEGED OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

// LegacyRenderSVGEllipse's paint half (G5 S1A and S2A): drawing the fill and the stroke of an ellipse or circle.
// These are LegacyRenderSVGEllipse member definitions moved here unchanged from rendering/svg/legacy/LegacyRenderSVGEllipse.cpp, which forwards to them through
// IntegratedSvgGeometryPaint (paint/g5/svg-geo/SvgGeometryPaintFamily.cpp), where each
// forwarded member is LegacyRenderSVGEllipse::<name>Implementation.

#include "config.h"
#include "LegacyRenderSVGEllipse.h"

#include "GraphicsContext.h"
#include "LegacyRenderSVGShapeInlines.h"
#include "SVGCircleElement.h"
#include "SVGElementTypeHelpers.h"
#include "SVGEllipseElement.h"
#include "SVGShapePath.h"
#include "StyleComputedStyle+GettersInlines.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

void LegacyRenderSVGEllipse::fillShapeImplementation(GraphicsContext& context) const
{
    if (hasPath()) {
        LegacyRenderSVGShape::fillShape(context);
        return;
    }
    context.fillEllipse(m_fillBoundingBox);
}

void LegacyRenderSVGEllipse::strokeShapeImplementation(GraphicsContext& context) const
{
    if (style().stroke().isNone() || !style().strokeWidth().isPossiblyPositive())
        return;
    if (hasPath()) {
        LegacyRenderSVGShape::strokeShape(context);
        return;
    }
    if (!style().strokeDashArray().isNone()) {
        // The dashes are where they would be along the same arcs of a <path>.
        context.strokePath(outlineOfEllipse(m_fillBoundingBox));
        return;
    }
    context.strokeEllipse(m_fillBoundingBox);
}

} // namespace WebCore
