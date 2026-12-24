/*
 * Copyright (C) 2006 Alexander Kellett <lypanov@kde.org>
 * Copyright (C) 2006 Apple Inc. All rights reserved.
 * Copyright (C) 2007 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) 2007, 2008, 2009 Rob Buis <buis@kde.org>
 * Copyright (C) 2009 Google, Inc.
 * Copyright (C) 2009 Dirk Schulze <krit@webkit.org>
 * Copyright (C) 2010 Patrick Gansterer <paroga@paroga.com>
 * Copyright (c) 2020, 2021, 2022 Igalia S.L.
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

// RenderSVGImage's layout half (G5 S1A and S2A): the viewport of an image and the layout pass.
// These are RenderSVGImage member definitions moved here unchanged from rendering/svg/RenderSVGImage.cpp, which forwards to them through
// IntegratedSvgGeometryLayout (layout/algorithms/g5/svg-geo/SvgGeometryLayoutFamily.cpp), where each
// forwarded member is RenderSVGImage::<name>Implementation.

#include "config.h"
#include "RenderSVGImage.h"

#include "AXNotificationSink.h"
#include "BitmapImage.h"
#include "GeometryUtilities.h"
#include "GraphicsContext.h"
#include "HitTestRequestStyle.h"
#include "HitTestResult.h"
#include "ImageBuffer.h"
#include "ImageQualityController.h"
#include "LayoutRepainter.h"
#include "PointerEventsHitRules.h"
#include "RenderElementStyleInlines.h"
#include "RenderImageResource.h"
#include "RenderLayer.h"
#include "RenderObjectInlines.h"
#include "RenderSVGModelObjectInlines.h"
#include "SVGElementTypeHelpers.h"
#include "SVGImageElement.h"
#include "SVGVisitedRendererTracking.h"
#include "Settings.h"
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

void RenderSVGImage::layoutImplementation()
{
    StackStats::LayoutCheckPoint layoutCheckPoint;

    LayoutRepainter repainter(*this);

    updateImageViewport();

    // Refresh the layout-rect size only. SVGContainerLayout assigns the container-relative location.
    setCurrentSVGLayoutRect({ currentSVGLayoutLocation(), enclosingLayoutRect(m_objectBoundingBox).size() });

    updateLayerTransform();
    updateCachedVisualOverflowRect();

    repainter.repaintAfterLayout();
    clearNeedsLayout();
}

bool RenderSVGImage::updateImageViewportImplementation()
{
    auto oldBoundaries = m_objectBoundingBox;
    m_objectBoundingBox = calculateObjectBoundingBox();

    bool updatedViewport = false;
    Ref imageElement = this->imageElement();
    URL imageSourceURL = protect(document())->encodingParseURL(imageElement->imageSourceURL());

    // Images with preserveAspectRatio=none should force non-uniform scaling. This can be achieved
    // by setting the image's container size to its intrinsic size.
    // See: http://www.w3.org/TR/SVG/single-page.html, 7.8 The ‘preserveAspectRatio’ attribute.
    if (imageElement->preserveAspectRatio().align() == SVGPreserveAspectRatioValue::SVG_PRESERVEASPECTRATIO_NONE) {
        if (RefPtr cachedImage = imageResource().cachedImage()) {
            LayoutSize intrinsicSize = cachedImage->imageSize({ }, style().usedZoom());
            if (intrinsicSize != imageResource().imageSize(style().usedZoom())) {
                imageResource().setContainerContext(roundedIntSize(intrinsicSize), imageSourceURL);
                updatedViewport = true;
            }
        }
    }

    if (oldBoundaries != m_objectBoundingBox) {
        if (!updatedViewport)
            imageResource().setContainerContext(enclosingIntRect(m_objectBoundingBox).size(), imageSourceURL);
        updatedViewport = true;
    }

    return updatedViewport;
}

} // namespace WebCore
