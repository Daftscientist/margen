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

// LegacyRenderSVGResourceMarker's paint half (G5 S2B): clipping to the marker viewport and drawing a marker. These are
// LegacyRenderSVGResourceMarker member definitions moved here unchanged from
// rendering/svg/legacy/LegacyRenderSVGResourceMarker.cpp, which keeps the marker geometry: boundaries, transformations
// and the reference point. The members that file forwards are defined here as
// LegacyRenderSVGResourceMarker::<name>Implementation; the ones only this half calls keep their names.

#include "config.h"
#include "LegacyRenderSVGResourceMarker.h"
#include "LegacyRenderSVGModelObjectInlines.h"

#include "GraphicsContext.h"
#include "LegacyRenderSVGResourceMarkerInlines.h"
#include "LegacyRenderSVGRoot.h"
#include "PaintInfo.h"
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/SVGResourceStageClients.h>

namespace WebCore {

void LegacyRenderSVGResourceMarker::applyViewportClipImplementation(PaintInfo& paintInfo)
{
    if (SVGRenderSupport::isOverflowHidden(*this))
        paintInfo.context().clip(m_viewport);
}

void LegacyRenderSVGResourceMarker::draw(PaintInfo& paintInfo, const AffineTransform& transform)
{
    Ref markerElement = this->markerElement();
    // An empty viewBox disables rendering.
    if (markerElement->hasAttribute(SVGNames::viewBoxAttr) && markerElement->hasEmptyViewBox())
        return;

    PaintInfo info(paintInfo);
    GraphicsContextStateSaver stateSaver(info.context());
    info.applyTransform(transform);
    LegacyRenderSVGContainer::paint(info, IntPoint());
}

} // namespace WebCore
