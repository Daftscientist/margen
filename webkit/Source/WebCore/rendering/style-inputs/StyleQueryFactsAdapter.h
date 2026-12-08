// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

namespace WebCore::StyleQueryFactsAdapter {

// G4 P2 (T-P2-context): the integrated Style::QueryFactsServices. It reads the live box tree and copies out the
// facts the length-resolution contexts (viewport factors, container units, container-style lookups) and the
// media/container/if() query evaluators consume: view facts (through Style::ResolverRenderServices, G4 P1),
// principal-box container facts, renderer styles, the compositor 3D capability and the anchor() / anchor-size()
// evaluation context. Stateless: every answer is read when it is asked, as the inline reads it replaces did.
//
// Explicit and idempotent; called by initializeG4StyleServices(), never from a static initializer. Installing the
// detached services over a living render tree is a bootstrap error.
void initializeQueryFactsServices();

} // namespace WebCore::StyleQueryFactsAdapter
