/*
 * Copyright (C) 2006 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) Research In Motion Limited 2010. All rights reserved.
 * Copyright (C) 2012 Adobe Systems Incorporated. All rights reserved.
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

// LegacyRenderSVGResourceRadialGradient's paint half (G5 S2B): building the radial gradient. These are
// LegacyRenderSVGResourceRadialGradient member definitions moved here unchanged from
// rendering/svg/legacy/LegacyRenderSVGResourceRadialGradient.cpp, which keeps the gradient attributes and points. The
// members that file forwards are defined here as LegacyRenderSVGResourceRadialGradient::<name>Implementation; the ones
// only this half calls keep their names.

#include "config.h"
#include "LegacyRenderSVGResourceRadialGradient.h"

#include "Gradient.h"
#include "LegacyRenderSVGResourceRadialGradientInlines.h"
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/SVGResourceStageClients.h>

namespace WebCore {

Ref<Gradient> LegacyRenderSVGResourceRadialGradient::buildGradientImplementation(const Style::ComputedStyle& style) const
{
    return Gradient::create(
        Gradient::RadialData { focalPoint(m_attributes), centerPoint(m_attributes), focalRadius(m_attributes), radius(m_attributes), 1 },
        gradientColorInterpolationMethod(),
        platformSpreadMethodFromSVGType(m_attributes.spreadMethod()),
        stopsByApplyingColorFilter(m_attributes.stops(), style),
        false);
}

} // namespace WebCore
