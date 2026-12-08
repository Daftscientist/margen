// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "StyleTheme.h"

#include <wtf/Assertions.h>

namespace WebCore::Style {

namespace {
StyleTheme* installedDefaultStyleTheme;
PlatformColorsDidChangeNotifier installedPlatformColorsNotifier;
}

StyleTheme& defaultStyleTheme()
{
    RELEASE_ASSERT_WITH_MESSAGE(installedDefaultStyleTheme, "StyleTheme must be installed before the first style resolution");
    return *installedDefaultStyleTheme;
}

void setDefaultStyleTheme(StyleTheme& theme)
{
    RELEASE_ASSERT_WITH_MESSAGE(!installedDefaultStyleTheme || installedDefaultStyleTheme == &theme, "Cannot install a different process-wide StyleTheme");
    installedDefaultStyleTheme = &theme;
}

void setPlatformColorsDidChangeNotifier(PlatformColorsDidChangeNotifier notifier)
{
    RELEASE_ASSERT_WITH_MESSAGE(!installedPlatformColorsNotifier || installedPlatformColorsNotifier == notifier, "Cannot register a different platform colors notifier");
    installedPlatformColorsNotifier = notifier;
}

void notifyPlatformColorsDidChange()
{
    if (installedPlatformColorsNotifier)
        installedPlatformColorsNotifier();
}

} // namespace WebCore::Style
