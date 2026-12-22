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

// RenderSVGResourceRadialGradient's paint half (G5 S1B): creating the radial gradient. These are
// RenderSVGResourceRadialGradient member definitions moved here unchanged from
// rendering/svg/RenderSVGResourceRadialGradient.cpp, which keeps the gradient attributes and invalidation. The members
// that file forwards are defined here as RenderSVGResourceRadialGradient::<name>Implementation; the ones only this half
// calls keep their names.

#include "config.h"
#include "RenderSVGResourceRadialGradient.h"

#include "Gradient.h"
#include "RenderObjectNode.h"
#include "RenderSVGModelObjectInlines.h"
#include "RenderSVGResourceRadialGradientInlines.h"
#include "RenderSVGShape.h"
#include "SVGElementTypeHelpers.h"
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/SVGResourceStageClients.h>

namespace WebCore {

RefPtr<Gradient> RenderSVGResourceRadialGradient::createGradientImplementation(const Style::ComputedStyle& style)
{
    if (!m_attributes)
        return nullptr;

    Ref radialGradientElement = this->radialGradientElement();
    auto centerPoint = SVGLengthContext::resolvePoint(radialGradientElement.ptr(), m_attributes->gradientUnits(), m_attributes->cx(), m_attributes->cy());
    auto radius = SVGLengthContext::resolveLength(radialGradientElement.ptr(), m_attributes->gradientUnits(), m_attributes->r());

    auto focalPoint = SVGLengthContext::resolvePoint(radialGradientElement.ptr(), m_attributes->gradientUnits(), m_attributes->fx(), m_attributes->fy());
    auto focalRadius = SVGLengthContext::resolveLength(radialGradientElement.ptr(), m_attributes->gradientUnits(), m_attributes->fr());

    return Gradient::create(
        Gradient::RadialData { focalPoint, centerPoint, focalRadius, radius, 1 },
        gradientColorInterpolationMethod(),
        platformSpreadMethodFromSVGType(m_attributes->spreadMethod()),
        stopsByApplyingColorFilter(m_attributes->stops(), style),
        false);
}

} // namespace WebCore
