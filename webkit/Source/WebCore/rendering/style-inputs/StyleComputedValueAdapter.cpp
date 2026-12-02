// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "StyleComputedValueAdapter.h"

#include "RenderBlock.h"
#include "StyleComputedStyle+GettersInlines.h"

namespace WebCore::StyleComputedValueAdapter {

UsedClear usedClear(const RenderElement& renderer)
{
    return Style::ComputedStyle::usedClear(renderer.style().clear(), renderer.containingBlock()->writingMode());
}

UsedFloat usedFloat(const RenderElement& renderer)
{
    return Style::ComputedStyle::usedFloat(renderer.style().floating(), renderer.containingBlock()->writingMode());
}

} // namespace WebCore::StyleComputedValueAdapter
