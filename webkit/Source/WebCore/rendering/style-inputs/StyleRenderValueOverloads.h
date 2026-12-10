// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include "StyleZoomPrimitivesInlines.h"
#include "TransformOperationData.h"

namespace WebCore {
class RenderElement;
namespace Style {
// Acquire the renderer geometry above style; the returned object contains only copied facts.
TransformOperationData transformOperationData(const FloatRect&, const RenderElement*);
int adjustForAbsoluteZoom(int, const RenderElement&);
float adjustFloatForAbsoluteZoom(float, const RenderElement&);
LayoutUnit adjustLayoutUnitForAbsoluteZoom(LayoutUnit, const RenderElement&);
LayoutSize adjustLayoutSizeForAbsoluteZoom(LayoutSize, const RenderElement&);
} // namespace Style
} // namespace WebCore
