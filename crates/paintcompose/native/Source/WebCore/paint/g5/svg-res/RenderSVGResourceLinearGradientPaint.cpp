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

// RenderSVGResourceLinearGradient's paint half (G5 S1B): creating the linear gradient. These are
// RenderSVGResourceLinearGradient member definitions moved here unchanged from
// rendering/svg/RenderSVGResourceLinearGradient.cpp, which keeps the gradient attributes and invalidation. The members
// that file forwards are defined here as RenderSVGResourceLinearGradient::<name>Implementation; the ones only this half
// calls keep their names.

#include "config.h"
#include "RenderSVGResourceLinearGradient.h"

#include "Gradient.h"
#include "RenderSVGModelObjectInlines.h"
#include "RenderSVGResourceLinearGradientInlines.h"
#include "RenderObjectNode.h"
#include "SVGElementTypeHelpers.h"
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/SVGResourceStageClients.h>

namespace WebCore {

RefPtr<Gradient> RenderSVGResourceLinearGradient::createGradientImplementation(const Style::ComputedStyle& style)
{
    if (!m_attributes)
        return nullptr;

    Ref linearGradientElement = this->linearGradientElement();
    auto startPoint = SVGLengthContext::resolvePoint(linearGradientElement.ptr(), m_attributes->gradientUnits(), m_attributes->x1(), m_attributes->y1());
    auto endPoint = SVGLengthContext::resolvePoint(linearGradientElement.ptr(), m_attributes->gradientUnits(), m_attributes->x2(), m_attributes->y2());

    return Gradient::create(
        Gradient::LinearData { startPoint, endPoint },
        gradientColorInterpolationMethod(),
        platformSpreadMethodFromSVGType(m_attributes->spreadMethod()),
        stopsByApplyingColorFilter(m_attributes->stops(), style),
        false);
}

} // namespace WebCore
