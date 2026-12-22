// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#pragma once

namespace WebCore {
class Settings;
}

namespace Margen {

// Applies WebKit's default for every WebCore setting (see scripts/gen-webkit-defaults.py).
void applyWebKitDefaults(WebCore::Settings&);

} // namespace Margen
