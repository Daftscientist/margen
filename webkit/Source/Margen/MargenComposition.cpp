// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "MargenComposition.h"

#include <WebCore/AXAccessibilityLayer.h>
#include <WebCore/AccessibilityRuntimeHostImpl.h>

// G4 P0 (PR #23) adds this header. Until that merges the G4 bootstrap does not exist and there is nothing to
// call; the guard keeps this file building in either merge order. Drop it once G4 P0 is on rust-workspace.
#if __has_include(<WebCore/G4StyleServices.h>)
#include <WebCore/G4StyleServices.h>
#define MARGEN_HAS_G4_STYLE_SERVICES 1
#endif

namespace Margen {

void composeEngine()
{
    // Installer slots, in this order (G7 design S13 and S17). Each layer's owner adds its one-line call in its
    // slot (additions only), not in Engine.cpp. G7 X-margen fixes the final order and removes the duplicate
    // registrations elsewhere (Page::Page, static initializers, the tool-compiled G5 registrar).

    // G4   compose bootstrap (lead decision 2026-12-01: first, right after ensurePlatformStrategiesInstalled()).
#if defined(MARGEN_HAS_G4_STYLE_SERVICES)
    WebCore::StyleCompose::initializeG4StyleServices();
#endif
    // G6   paint backend: WebCore::installSkiaPaintBackend(); the GPU module when USE(MARGEN_GPU)
    // G3   DOM layers: WebCore::registerEngineDOMLayers() (Page::Page keeps its call; idempotent)
    // G5   stage attach: the integrated render-stage installer (G5IntegratedStageRegistration)
    // P0A  accessibility: the layer, and pagerun's page-free operations (never null: AXR must not need a page for them)
    WebCore::registerAccessibilityLayer(WebCore::axtreeLayer());
    WebCore::registerAccessibilityPageFreeOperations(WebCore::pagerunAccessibilityPageFreeOperations());
    // OVL  paintcompose: page-overlay layer factory
    // AN   paintcompose: accelerated-animation factory
}

} // namespace Margen
