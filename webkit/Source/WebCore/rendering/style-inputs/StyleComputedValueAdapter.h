// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <stdint.h>

namespace WebCore {
class RenderElement;
enum class UsedClear : uint8_t;
enum class UsedFloat : uint8_t;

namespace StyleComputedValueAdapter {
UsedClear usedClear(const RenderElement&);
UsedFloat usedFloat(const RenderElement&);
}
} // namespace WebCore
