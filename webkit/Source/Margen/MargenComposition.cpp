// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "MargenComposition.h"

namespace Margen {

void composeEngine()
{
    // Installer slots, in this order (G7 design S13 and S17). Each layer's owner adds its one-line call here
    // (additions only), not in Engine.cpp. G7 X-margen fixes the final order and removes the duplicate
    // registrations elsewhere (Page::Page, static initializers, the tool-compiled G5 registrar).
    //   G4   compose bootstrap: WebCore::StyleCompose::initializeG4StyleServices() (lead decision 2026-12-01:
    //        first, right after ensurePlatformStrategiesInstalled())
    //   G6   paint backend: WebCore::installSkiaPaintBackend(); the GPU module when USE(MARGEN_GPU)
    //   G3   DOM layers: WebCore::registerEngineDOMLayers() (Page::Page keeps its call; idempotent)
    //   G5   stage attach: the integrated render-stage installer (G5IntegratedStageRegistration)
    //   P0A  accessibility: WebCore::registerAccessibilityLayer(axtreeLayer())
    //   OVL  paintcompose: page-overlay layer factory
    //   AN   paintcompose: accelerated-animation factory
}

} // namespace Margen
