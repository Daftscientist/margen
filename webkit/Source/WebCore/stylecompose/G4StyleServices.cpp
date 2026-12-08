// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "G4StyleServices.h"

#include "DocumentServicesProvider.h"
#include "StyleQueryFactsAdapter.h"
#include "StyleResolverInputsAdapter.h"
#include "StyleScopeInvalidationAdapter.h"
#include "StyleTheme.h"
#include "StyleThemeAdwaita.h"
#include <wtf/Assertions.h>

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
    // RenderTheme forwards its style operations (and paints with the shared color cache) through
    // StyleThemeAdwaita::singleton(); the theme style resolution reads must be that same object.
    RELEASE_ASSERT_WITH_MESSAGE(&Style::defaultStyleTheme() == &StyleThemeAdwaita::singleton(), "The renderer-bound Adwaita style theme must be the installed default StyleTheme");
    Style::setPlatformColorsDidChangeNotifier(restyleAllPagesAfterPlatformColorsChange);
    initializeResolverRenderServices();
    StyleQueryFactsAdapter::initializeQueryFactsServices();
    initializeScopeInvalidationServices();
    servicesInitialized = true;
}

bool g4StyleServicesInitialized()
{
    return servicesInitialized;
}

} // namespace WebCore::StyleCompose
