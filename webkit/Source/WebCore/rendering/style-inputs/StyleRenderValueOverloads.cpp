// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "StyleRenderValueOverloads.h"

#include "RenderElement.h"
#include "LegacyRenderSVGModelObject.h"
#include "MotionPath.h"
#include "RenderSVGModelObject.h"

namespace WebCore::Style {

TransformOperationData transformOperationData(const FloatRect& box, const RenderElement* renderer)
{
    return TransformOperationData { box,
        renderer ? MotionPath::motionPathDataForRenderer(*renderer) : std::nullopt,
        renderer && isAnyOf<RenderSVGModelObject, LegacyRenderSVGModelObject>(renderer) };
}


int adjustForAbsoluteZoom(int value, const RenderElement& renderer)
{
    return adjustForAbsoluteZoom(value, renderer.style());
}

float adjustFloatForAbsoluteZoom(float value, const RenderElement& renderer)
{
    return adjustFloatForAbsoluteZoom(value, renderer.style());
}

LayoutUnit adjustLayoutUnitForAbsoluteZoom(LayoutUnit value, const RenderElement& renderer)
{
    return adjustLayoutUnitForAbsoluteZoom(value, renderer.style());
}

LayoutSize adjustLayoutSizeForAbsoluteZoom(LayoutSize value, const RenderElement& renderer)
{
    return adjustLayoutSizeForAbsoluteZoom(value, renderer.style());
}

} // namespace WebCore::Style
