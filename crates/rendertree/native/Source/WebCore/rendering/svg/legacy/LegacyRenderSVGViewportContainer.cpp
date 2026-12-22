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

#include "config.h"
#include "LegacyRenderSVGViewportContainer.h"
#include "LegacyRenderSVGModelObjectInlines.h"

#include "GraphicsContext.h"
#include "PaintInfo.h"
#include "RenderView.h"
#include "SVGElementTypeHelpers.h"
#include "SVGSVGElement.h"
#include <WebCore/SvgGeometryStageClients.h>
#include <WebCore/SvgGeometryStageState.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(LegacyRenderSVGViewportContainer);

LegacyRenderSVGViewportContainer::LegacyRenderSVGViewportContainer(SVGSVGElement& element, Style::ComputedStyle&& style)
    : LegacyRenderSVGContainer(Type::LegacySVGViewportContainer, element, WTF::move(style))
{
    ASSERT(isLegacyRenderSVGViewportContainer());
}

LegacyRenderSVGViewportContainer::~LegacyRenderSVGViewportContainer() = default;

SVGSVGElement& LegacyRenderSVGViewportContainer::svgSVGElement() const
{
    return downcast<SVGSVGElement>(LegacyRenderSVGContainer::element());
}

void LegacyRenderSVGViewportContainer::determineIfLayoutSizeChanged()
{
    svgGeometryLayoutClient(*this).determineIfLayoutSizeChanged(*this);
}

void LegacyRenderSVGViewportContainer::applyViewportClip(PaintInfo& paintInfo)
{
    svgGeometryPaintClient(*this).applyViewportClip(*this, paintInfo);
}

void LegacyRenderSVGViewportContainer::calcViewport()
{
    svgGeometryLayoutClient(*this).calcViewport(*this);
}

bool LegacyRenderSVGViewportContainer::calculateLocalTransform()
{
    m_didTransformToRootUpdate = m_needsTransformUpdate || SVGRenderSupport::transformToRootChanged(parent());
    if (!m_needsTransformUpdate)
        return false;

    m_elementTransform = protect(svgSVGElement())->animatedLocalTransform();
    m_localToParentTransform = m_elementTransform * AffineTransform::makeTranslation(toFloatSize(m_viewport.location())) * viewportTransform();
    m_needsTransformUpdate = false;
    return true;
}

AffineTransform LegacyRenderSVGViewportContainer::viewportTransform() const
{
    return protect(svgSVGElement())->viewBoxToViewTransform(m_viewport.width(), m_viewport.height());
}

bool LegacyRenderSVGViewportContainer::pointIsInsideViewportClip(const FloatPoint& pointInParent)
{
    // Respect the viewport clip (which is in parent coords, before the element's own transform)
    if (!SVGRenderSupport::isOverflowHidden(*this))
        return true;

    return m_viewport.contains(valueOrDefault(m_elementTransform.inverse()).mapPoint(pointInParent));
}

void LegacyRenderSVGViewportContainer::paint(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    svgGeometryPaintClient(*this).paint(*this, paintInfo, paintOffset);
}

}
