// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "AdwaitaThemeState.h"
#include <wtf/NeverDestroyed.h>
namespace WebCore {
namespace {
uint64_t accentGeneration;
Color& sharedAccentColor()
{
    static NeverDestroyed<Color> color { SRGBA<uint8_t> { 52, 132, 228 } };
    return color;
}
}
Color AdwaitaThemeState::accentColor()
{
    return sharedAccentColor();
}
bool AdwaitaThemeState::setAccentColor(const Color& color)
{
    if (sharedAccentColor() == color)
        return false;
    sharedAccentColor() = color;
    ++accentGeneration;
    return true;
}
uint64_t AdwaitaThemeState::generation()
{
    return accentGeneration;
}
}
