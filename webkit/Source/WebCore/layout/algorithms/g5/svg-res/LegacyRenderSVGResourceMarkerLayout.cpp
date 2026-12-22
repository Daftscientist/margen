/*
 * Copyright (C) 2004, 2005, 2007, 2008 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) 2004, 2005, 2006, 2007, 2008 Rob Buis <buis@kde.org>
 * Copyright (C) Research In Motion Limited 2009-2010. All rights reserved.
 * Copyright (C) 2023 Apple Inc. All rights reserved.
 * Copyright (C) 2016 Google Inc. All rights reserved.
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

// LegacyRenderSVGResourceMarker's layout half (G5 S2B): the layout of a legacy marker and its viewport calculation.
// These are LegacyRenderSVGResourceMarker member definitions moved here unchanged from
// rendering/svg/legacy/LegacyRenderSVGResourceMarker.cpp, which keeps the marker geometry: boundaries, transformations
// and the reference point. The members that file forwards are defined here as
// LegacyRenderSVGResourceMarker::<name>Implementation; the ones only this half calls keep their names.

#include "config.h"
#include "LegacyRenderSVGResourceMarker.h"
#include "LegacyRenderSVGModelObjectInlines.h"

#include "GraphicsContext.h"
#include "LegacyRenderSVGResourceMarkerInlines.h"
#include "LegacyRenderSVGRoot.h"
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/SVGResourceStageClients.h>

namespace WebCore {

void LegacyRenderSVGResourceMarker::layoutImplementation()
{
    StackStats::LayoutCheckPoint layoutCheckPoint;
    // Invalidate all resources if our layout changed.
    if (everHadLayout() && selfNeedsLayout())
        LegacyRenderSVGRoot::addResourceForClientInvalidation(this);

    // RenderSVGHiddenContainer overwrites layout(). We need the
    // layouting of LegacyRenderSVGContainer for calculating  local
    // transformations and repaint.
    LegacyRenderSVGContainer::layout();
}

void LegacyRenderSVGResourceMarker::calcViewportImplementation()
{
    if (!selfNeedsLayout())
        return;

    Ref markerElement = this->markerElement();
    SVGLengthContext lengthContext(markerElement.ptr());
    float w = markerElement->markerWidth().value(lengthContext);
    float h = markerElement->markerHeight().value(lengthContext);
    m_viewport = FloatRect(0, 0, w, h);
}

} // namespace WebCore
