/*
 * Copyright (C) 2006 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) Research In Motion Limited 2010. All rights reserved.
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
#include "LegacyRenderSVGResourceLinearGradient.h"
#include "LegacyRenderSVGResourceGradientInlines.h"

#include "LegacyRenderSVGResourceLinearGradientInlines.h"
#include <WebCore/SVGResourceStageClients.h>
#include <WebCore/SVGResourceStageState.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(LegacyRenderSVGResourceLinearGradient);

LegacyRenderSVGResourceLinearGradient::LegacyRenderSVGResourceLinearGradient(SVGLinearGradientElement& element, Style::ComputedStyle&& style)
    : LegacyRenderSVGResourceGradient(Type::LegacySVGResourceLinearGradient, element, WTF::move(style))
{
}

LegacyRenderSVGResourceLinearGradient::~LegacyRenderSVGResourceLinearGradient() = default;

bool LegacyRenderSVGResourceLinearGradient::collectGradientAttributes()
{
    m_attributes = LinearGradientAttributes();
    return protect(linearGradientElement())->collectGradientAttributes(m_attributes);
}

FloatPoint LegacyRenderSVGResourceLinearGradient::startPoint(const LinearGradientAttributes& attributes) const
{
    return SVGLengthContext::resolvePoint(protect(linearGradientElement()).ptr(), attributes.gradientUnits(), attributes.x1(), attributes.y1());
}

FloatPoint LegacyRenderSVGResourceLinearGradient::endPoint(const LinearGradientAttributes& attributes) const
{
    return SVGLengthContext::resolvePoint(protect(linearGradientElement()).ptr(), attributes.gradientUnits(), attributes.x2(), attributes.y2());
}

// Forwarding members: the original signatures stay here (vtable slots and every caller outside the halves). The bodies
// are the <name>Implementation members, defined in paint/g5/svg-res/LegacyRenderSVGResourceLinearGradientPaint.cpp and
// reached through the typed families of rendering/stage/svg-res/SVGResourceStageClients.h.

StageOwnedPtr<Gradient> LegacyRenderSVGResourceLinearGradient::buildGradient(const Style::ComputedStyle& style) const
{
    return svgResourcePaintClient(*this).buildGradient(*this, style);
}

}
