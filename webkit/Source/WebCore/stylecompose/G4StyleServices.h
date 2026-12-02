// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// stylecompose: integrated (upper) G4 style services. Lower cssstyle code never calls
// these; it receives its theme/provider/client explicitly through a session. Compose
// code (P1-P11 adapters) obtains the integrated implementations here.

namespace WebCore::Style {
class StyleTheme;
}

namespace WebCore::StyleCompose {

// Called once from the engine bootstrap (Margen Engine initialization, G7/lead hook),
// before any style resolution. Explicit and referenced, so it survives thin archives;
// idempotent. There is no lazy or static-initializer fallback.
WEBCORE_EXPORT void initializeG4StyleServices();
WEBCORE_EXPORT bool g4StyleServicesInitialized();

// The integrated platform style theme. Until P7 lands this forwards every operation to
// RenderTheme::singleton() unchanged, so behavior is identical to direct calls.
// RELEASE_ASSERTs that initializeG4StyleServices() ran.
WEBCORE_EXPORT Style::StyleTheme& integratedStyleTheme();

} // namespace WebCore::StyleCompose
