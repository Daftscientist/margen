// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "StyleComputedValueAdapter.h"

#include "RenderBlock.h"
#include "StyleComputedStyle+GettersInlines.h"

namespace WebCore::StyleComputedValueAdapter {

UsedClear usedClear(const RenderElement& renderer)
{
    auto computedClear = renderer.style().clear();
    auto writingMode = renderer.containingBlock()->writingMode();
    return Style::ComputedStyle::usedClear(computedClear, writingMode);
}

UsedFloat usedFloat(const RenderElement& renderer)
{
    auto computedFloat = renderer.style().floating();
    auto writingMode = renderer.containingBlock()->writingMode();
    return Style::ComputedStyle::usedFloat(computedFloat, writingMode);
}

} // namespace WebCore::StyleComputedValueAdapter
