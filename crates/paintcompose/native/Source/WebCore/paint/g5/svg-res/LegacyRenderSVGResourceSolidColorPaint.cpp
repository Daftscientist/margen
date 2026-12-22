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

// LegacyRenderSVGResourceSolidColor's paint half (G5 S2B): applying a solid colour to a fill or a stroke. These are
// LegacyRenderSVGResourceSolidColor member definitions moved here unchanged from
// rendering/svg/legacy/LegacyRenderSVGResourceSolidColor.cpp, which keeps construction and the colour. The members that
// file forwards are defined here as LegacyRenderSVGResourceSolidColor::<name>Implementation; the ones only this half
// calls keep their names.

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
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/SVGResourceStageClients.h>

namespace WebCore {

auto LegacyRenderSVGResourceSolidColor::applyResourceImplementation(RenderElement& renderer, const Style::ComputedStyle& style, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode) -> OptionSet<ApplyResult>
{
    ASSERT(context);
    ASSERT(!resourceMode.isEmpty());

    bool isRenderingMask = renderer.view().frameView().paintBehavior().contains(PaintBehavior::RenderingSVGClipOrMask);

    Style::ColorResolver colorResolver { style };

    if (resourceMode.contains(RenderSVGResourceMode::ApplyToFill)) {
        if (!isRenderingMask)
            context->setAlpha(Style::evaluate<float>(style.fillOpacity()));
        else
            context->setAlpha(1);
        context->setFillColor(colorResolver.colorApplyingColorFilter(m_color));
        if (isRenderingMask)
            context->setFillRule(style.clipRule());
        else
            context->setFillRule(style.fillRule());

        if (resourceMode.contains(RenderSVGResourceMode::ApplyToText))
            context->setTextDrawingMode(TextDrawingMode::Fill);
    } else if (resourceMode.contains(RenderSVGResourceMode::ApplyToStroke)) {
        // When rendering the mask for a LegacyRenderSVGResourceClipper, the stroke code path is never hit.
        ASSERT(!isRenderingMask);
        context->setAlpha(Style::evaluate<float>(style.strokeOpacity()));
        context->setStrokeColor(colorResolver.colorApplyingColorFilter(m_color));

        SVGRenderSupport::applyStrokeStyleToContext(*context, style, renderer);

        if (resourceMode.contains(RenderSVGResourceMode::ApplyToText))
            context->setTextDrawingMode(TextDrawingMode::Stroke);
    }

    return { ApplyResult::ResourceApplied };
}

void LegacyRenderSVGResourceSolidColor::postApplyResourceImplementation(RenderElement&, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode, const Path* path, const RenderElement* shape)
{
    ASSERT(context);
    ASSERT(!resourceMode.isEmpty());
    fillAndStrokePathOrShape(*context, resourceMode, path, shape);
}

} // namespace WebCore
