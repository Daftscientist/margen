// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <memory>
#include <wtf/Forward.h>

namespace WebCore {

class FilterEffect;
class FilterEffectApplier;
enum class FilterRenderingMode : uint8_t;

// The applier of `effect` for `mode` (nullptr when the effect has none for that mode). Called by the Skia paint backend.
std::unique_ptr<FilterEffectApplier> createFilterEffectApplier(const FilterEffect&, FilterRenderingMode);

} // namespace WebCore
