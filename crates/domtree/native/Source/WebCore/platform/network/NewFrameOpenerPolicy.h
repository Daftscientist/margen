// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <cstdint>

namespace WebCore {

enum class NewFrameOpenerPolicy : uint8_t {
    Suppress,
    Allow
};

} // namespace WebCore
