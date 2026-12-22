/*
 * Copyright (C) 2004, 2005, 2007 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) 2004, 2005, 2007 Rob Buis <buis@kde.org>
 * Copyright (C) 2007 Eric Seidel <eric@webkit.org>
 * Copyright (C) 2009 Google, Inc.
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

// LegacyRenderSVGViewportContainer's paint half (G5 S1A and S2A): clipping to the viewport and painting.
// These are LegacyRenderSVGViewportContainer member definitions moved here unchanged from rendering/svg/legacy/LegacyRenderSVGViewportContainer.cpp, which forwards to them through
// IntegratedSvgGeometryPaint (paint/g5/svg-geo/SvgGeometryPaintFamily.cpp), where each
// forwarded member is LegacyRenderSVGViewportContainer::<name>Implementation.

#include "config.h"
#include "LegacyRenderSVGViewportContainer.h"
#include "LegacyRenderSVGModelObjectInlines.h"

#include "GraphicsContext.h"
#include "PaintInfo.h"
#include "RenderView.h"
#include "SVGElementTypeHelpers.h"
#include "SVGSVGElement.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

void LegacyRenderSVGViewportContainer::applyViewportClipImplementation(PaintInfo& paintInfo)
{
    if (!SVGRenderSupport::isOverflowHidden(*this))
        return;

    if (m_elementTransform.isIdentity()) {
        paintInfo.context().clip(m_viewport);
        return;
    }

    // The context is in the parent's coordinates here, and the element's transform moves its viewport.
    Path viewport;
    viewport.addRect(m_viewport);
    viewport.transform(m_elementTransform);
    paintInfo.context().clipPath(viewport);
}

void LegacyRenderSVGViewportContainer::paintImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    // An empty viewBox disables rendering.
    if (svgSVGElement().hasEmptyViewBox())
        return;

    LegacyRenderSVGContainer::paint(paintInfo, paintOffset);
}

} // namespace WebCore
