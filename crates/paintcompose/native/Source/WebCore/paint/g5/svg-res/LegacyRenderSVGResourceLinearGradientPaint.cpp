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

// LegacyRenderSVGResourceLinearGradient's paint half (G5 S2B): building the linear gradient. These are
// LegacyRenderSVGResourceLinearGradient member definitions moved here unchanged from
// rendering/svg/legacy/LegacyRenderSVGResourceLinearGradient.cpp, which keeps the gradient attributes and points. The
// members that file forwards are defined here as LegacyRenderSVGResourceLinearGradient::<name>Implementation; the ones
// only this half calls keep their names.

#include "config.h"
#include "LegacyRenderSVGResourceLinearGradient.h"
#include "Gradient.h"
#include "LegacyRenderSVGResourceGradientInlines.h"

#include "LegacyRenderSVGResourceLinearGradientInlines.h"
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/SVGResourceStageClients.h>

namespace WebCore {

Ref<Gradient> LegacyRenderSVGResourceLinearGradient::buildGradientImplementation(const Style::ComputedStyle& style) const
{
    return Gradient::create(
        Gradient::LinearData { startPoint(m_attributes), endPoint(m_attributes) },
        gradientColorInterpolationMethod(),
        platformSpreadMethodFromSVGType(m_attributes.spreadMethod()),
        stopsByApplyingColorFilter(m_attributes.stops(), style),
        false);
}

} // namespace WebCore
