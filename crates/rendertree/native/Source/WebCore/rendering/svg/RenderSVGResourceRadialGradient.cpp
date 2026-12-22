/*
 * Copyright (C) 2006 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) Research In Motion Limited 2010. All rights reserved.
 * Copyright (C) 2021, 2022, 2023 Igalia S.L.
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
#include "RenderSVGResourceRadialGradient.h"

#include "RenderObjectNode.h"
#include "RenderSVGModelObjectInlines.h"
#include "RenderSVGResourceRadialGradientInlines.h"
#include "RenderSVGShape.h"
#include "SVGElementTypeHelpers.h"
#include <WebCore/SVGResourceStageClients.h>
#include <WebCore/SVGResourceStageState.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderSVGResourceRadialGradient);

RenderSVGResourceRadialGradient::RenderSVGResourceRadialGradient(SVGRadialGradientElement& element, Style::ComputedStyle&& style)
    : RenderSVGResourceGradient(Type::SVGResourceRadialGradient, element, WTF::move(style))
{
}

RenderSVGResourceRadialGradient::~RenderSVGResourceRadialGradient() = default;

void RenderSVGResourceRadialGradient::collectGradientAttributesIfNeeded()
{
    if (m_attributes.has_value())
        return;

    Ref radialGradientElement = this->radialGradientElement();
    radialGradientElement->synchronizeAllLazyAttributes();

    auto attributes = RadialGradientAttributes { };
    if (radialGradientElement->collectGradientAttributes(attributes))
        m_attributes = WTF::move(attributes);
}

// Forwarding members: the original signatures stay here (vtable slots and every caller outside the halves). The bodies
// are the <name>Implementation members, defined in paint/g5/svg-res/RenderSVGResourceRadialGradientPaint.cpp and
// reached through the typed families of rendering/stage/svg-res/SVGResourceStageClients.h.

StageOwnedPtr<Gradient> RenderSVGResourceRadialGradient::createGradient(const Style::ComputedStyle& style)
{
    return svgResourcePaintClient(*this).createGradient(*this, style);
}

}
