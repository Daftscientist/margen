// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "G4StyleServices.h"

#include "StyleThemeAdwaita.h"
#include "StyleTheme.h"
#include "StyleScopeInvalidationAdapter.h"

namespace WebCore::StyleCompose {

using namespace Style;

namespace {
bool initialized;
}

void initializeG4StyleServices()
{
    initializeDefaultStyleTheme();
    initializeScopeInvalidationServices();
    initialized = true;
}

bool g4StyleServicesInitialized()
{
    return initialized;
}

StyleTheme& integratedStyleTheme()
{
    RELEASE_ASSERT(initialized);
    return Style::defaultStyleTheme();
}

} // namespace WebCore::StyleCompose
