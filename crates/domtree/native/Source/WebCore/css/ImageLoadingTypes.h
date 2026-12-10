// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <cstdint>
#include <wtf/OptionSet.h>

namespace WebCore {

enum class ImageLoading : uint8_t { Immediate, DeferredUntilVisible };

} // namespace WebCore
