// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include "Color.h"
#include <cstdint>
namespace WebCore {
// Scalar platform preference shared by style and painting, with no theme vtable.
class AdwaitaThemeState {
public:
    static Color accentColor();
    static bool setAccentColor(const Color&);
    static uint64_t generation();
};
}
