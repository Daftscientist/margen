/*
 * Copyright (C) 2007 Eric Seidel <eric@webkit.org>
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

// RenderSVGGradientStop's layout half (G5 S1B): the layout of a gradient stop (there is nothing to lay out). These are
// RenderSVGGradientStop member definitions moved here unchanged from rendering/svg/RenderSVGGradientStop.cpp, which
// keeps the stop's style change handling. The members that file forwards are defined here as
// RenderSVGGradientStop::<name>Implementation; the ones only this half calls keep their names.

#include "config.h"
#include "RenderSVGGradientStop.h"
#include "RenderObjectNode.h"

#include "ContainerNodeInlines.h"
#include "ElementInlines.h"
#include "LegacyRenderSVGResourceContainer.h"
#include "RenderSVGGradientStopInlines.h"
#include "RenderSVGResourceGradient.h"
#include "SVGElementTypeHelpers.h"
#include "SVGGradientElement.h"
#include "SVGNames.h"
#include "SVGStopElement.h"
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/SVGResourceStageClients.h>

namespace WebCore {

using namespace SVGNames;

void RenderSVGGradientStop::layoutImplementation()
{
    StackStats::LayoutCheckPoint layoutCheckPoint;
    clearNeedsLayout();
}

} // namespace WebCore
