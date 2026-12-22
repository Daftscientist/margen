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

// LegacyRenderSVGViewportContainer's layout half (G5 S1A and S2A): the viewport of a nested svg element.
// These are LegacyRenderSVGViewportContainer member definitions moved here unchanged from rendering/svg/legacy/LegacyRenderSVGViewportContainer.cpp, which forwards to them through
// IntegratedSvgGeometryLayout (layout/algorithms/g5/svg-geo/SvgGeometryLayoutFamily.cpp), where each
// forwarded member is LegacyRenderSVGViewportContainer::<name>Implementation.

#include "config.h"
#include "LegacyRenderSVGViewportContainer.h"
#include "LegacyRenderSVGModelObjectInlines.h"

#include "GraphicsContext.h"
#include "RenderView.h"
#include "SVGElementTypeHelpers.h"
#include "SVGSVGElement.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

void LegacyRenderSVGViewportContainer::determineIfLayoutSizeChangedImplementation()
{
    m_isLayoutSizeChanged = svgSVGElement().hasRelativeLengths() && selfNeedsLayout();
}

void LegacyRenderSVGViewportContainer::calcViewportImplementation()
{
    Ref element = svgSVGElement();
    SVGLengthContext lengthContext(element.ptr());
    FloatRect newViewport(element->x().value(lengthContext), element->y().value(lengthContext), element->width().value(lengthContext), element->height().value(lengthContext));

    if (m_viewport == newViewport)
        return;

    m_viewport = newViewport;

    invalidateCachedBoundaries();
    setNeedsTransformUpdate();
}

} // namespace WebCore
