// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "G4StyleServices.h"

#include "DocumentServicesProvider.h"
#include "StyleScopeInvalidationAdapter.h"
#include "StyleTheme.h"
#include "StyleThemeAdwaita.h"

namespace WebCore::StyleCompose {

namespace {
bool servicesInitialized;

// Total effect of a platform color change before the theme moved below rendering:
// cache clear (the theme) and a restyle of every page (here).
void restyleAllPagesAfterPlatformColorsChange()
{
    DocumentServicesProvider::current().updateStyleForAllPagesAfterGlobalChangeInEnvironment();
}
}

void initializeG4StyleServices()
{
    initializeDefaultStyleTheme();
    Style::setPlatformColorsDidChangeNotifier(restyleAllPagesAfterPlatformColorsChange);
    initializeScopeInvalidationServices();
    servicesInitialized = true;
}

bool g4StyleServicesInitialized()
{
    return servicesInitialized;
}

} // namespace WebCore::StyleCompose
