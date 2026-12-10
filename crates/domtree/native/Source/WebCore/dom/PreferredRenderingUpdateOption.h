// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <cstdint>
#include <wtf/OptionSet.h>

namespace WebCore {

enum class PreferredRenderingUpdateOption : uint8_t {
    IncludeThrottlingReasons    = 1 << 0,
    IncludeAnimationsFrameRate  = 1 << 1
};

} // namespace WebCore
