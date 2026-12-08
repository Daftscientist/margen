// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "G4StyleServices.h"

#include "StyleScopeInvalidationAdapter.h"
#include "StyleThemeAdwaita.h"

namespace WebCore::StyleCompose {

namespace {
bool servicesInitialized;
}

void initializeG4StyleServices()
{
    initializeDefaultStyleTheme();
    initializeScopeInvalidationServices();
    servicesInitialized = true;
}

bool g4StyleServicesInitialized()
{
    return servicesInitialized;
}

} // namespace WebCore::StyleCompose
