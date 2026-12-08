// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <wtf/Forward.h>

namespace WebCore {

enum class FontTechnology : uint8_t;

// Whether the platform font backend can load web fonts of this `format()` / `tech()` (CSS @supports font-format() and font-tech()).
// The engine answers from FontCustomPlatformData; a standalone parser build (crates/cssparse) supplies its own table.
bool supportsFontFormat(const String&);
bool supportsFontTechnology(const FontTechnology&);

} // namespace WebCore
