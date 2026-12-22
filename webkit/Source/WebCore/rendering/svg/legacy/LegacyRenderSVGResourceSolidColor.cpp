/*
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
#include "LegacyRenderSVGResourceSolidColor.h"

#include "GraphicsContext.h"
#include "LocalFrameViewBase.h"
#include "RenderElement.h"
#include "RenderObjectDocument.h"
#include "RenderView.h"
#include "SVGRenderSupport.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include <WebCore/SVGResourceStageClients.h>
#include <WebCore/SVGResourceStageState.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(LegacyRenderSVGResourceSolidColor);

LegacyRenderSVGResourceSolidColor::LegacyRenderSVGResourceSolidColor() = default;

LegacyRenderSVGResourceSolidColor::~LegacyRenderSVGResourceSolidColor() = default;

// Forwarding members: the original signatures stay here (vtable slots and every caller outside the halves). The bodies
// are the <name>Implementation members, defined in paint/g5/svg-res/LegacyRenderSVGResourceSolidColorPaint.cpp and
// reached through the typed families of rendering/stage/svg-res/SVGResourceStageClients.h.

auto LegacyRenderSVGResourceSolidColor::applyResource(RenderElement& renderer, const Style::ComputedStyle& style, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode) -> OptionSet<ApplyResult>
{
    return svgResourcePaintClient(renderer).applyResource(*this, renderer, style, context, resourceMode);
}

void LegacyRenderSVGResourceSolidColor::postApplyResource(RenderElement& renderer, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode, const Path* path, const RenderElement* shape)
{
    svgResourcePaintClient(renderer).postApplyResource(*this, renderer, context, resourceMode, path, shape);
}

}
