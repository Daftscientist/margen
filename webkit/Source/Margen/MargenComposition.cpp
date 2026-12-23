// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "MargenComposition.h"

#include <WebCore/AXAccessibilityLayer.h>
#include <WebCore/AXPlatformBridge.h>
#include <WebCore/AccessibilityAtspi.h>
#include <WebCore/AccessibilityRuntimeHostImpl.h>
#include <WebCore/EngineDOMLayers.h>
#include <WebCore/IntegratedCompositing.h>
#include <WebCore/PageRecorder.h>
#include <WebCore/RenderStageServices.h>
#include <WebCore/G4StyleServices.h>

namespace Margen {

void composeEngine()
{
    // Installer slots, in this order (G7 design S13 and S17). Each layer's owner adds its one-line call in its
    // slot (additions only), not in Engine.cpp. G7 X-margen fixes the final order and removes the duplicate
    // registrations elsewhere (Page::Page, static initializers, the tool-compiled G5 registrar).

    // G4   compose bootstrap (lead decision 2026-12-01: first, right after ensurePlatformStrategiesInstalled()).
    WebCore::StyleCompose::initializeG4StyleServices();
    // The style composer's registrations with the style layer: the document update driver and the computed-value
    // operations. Before registerEngineDOMLayers(), so no document gets render state without a driver.
    WebCore::StyleCompose::registerUpdateDriver();
    WebCore::StyleCompose::registerComputedStyleServices();
    // G6   paint backend: WebCore::installSkiaPaintBackend(); the GPU module when USE(MARGEN_GPU)
    // G3   DOM layers: documents created before the first Page (the standalone-document entry of the embedding host) see the
    //      real style, render, animation, markup and SVG layers, not the null ones (Page::Page keeps its call; idempotent).
    WebCore::registerEngineDOMLayers();
    // G5   stage attach: the integrated render-stage installer (G5IntegratedStageRegistration)
    // paintcompose: the compositing client of every render tree (layer compositor, backings, tiled backing). The
    //      paint bodies reach compositing only through it; a tree without it paints as with accelerated compositing off.
    WebCore::registerIntegratedRenderStageInstaller(WebCore::installIntegratedCompositing);
    // paintcompose: the page painter of paintlist, so recordPage(window_or_element) gives a display list.
    WebCore::installPageRecorder();
    // P0A  accessibility: the layer, and pagerun's page-free operations (never null: AXR must not need a page for them)
    WebCore::registerAccessibilityLayer(WebCore::axtreeLayer());
    WebCore::registerAccessibilityPageFreeOperations(WebCore::pagerunAccessibilityPageFreeOperations());
#if USE(ATSPI)
    // The host adapter that shows the accessibility tree to assistive technology on Linux.
    WebCore::installAXPlatformBridge(WebCore::atspiAccessibilityBridge());
#endif
    // OVL  paintcompose: page-overlay layer factory
    // AN   paintcompose: accelerated-animation factory
}

} // namespace Margen
