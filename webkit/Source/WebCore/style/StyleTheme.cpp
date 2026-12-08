// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "StyleTheme.h"

#include <wtf/Assertions.h>

namespace WebCore::Style {

namespace {
StyleTheme* installedDefaultStyleTheme;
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

} // namespace WebCore::Style
