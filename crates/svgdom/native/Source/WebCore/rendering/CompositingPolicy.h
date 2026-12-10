// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <cstdint>
#include <wtf/OptionSet.h>

namespace WebCore {

enum class CompositingPolicy : bool {
Normal,
Conservative, // Used in low memory situations.
};

} // namespace WebCore
