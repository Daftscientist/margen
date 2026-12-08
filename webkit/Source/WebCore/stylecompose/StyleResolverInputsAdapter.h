// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

namespace WebCore::StyleCompose {

// G4 P1 (stylecompose): the integrated Style::ResolverRenderServices (renderer facts and the render view font action)
// and the upper compatibility definitions of the resolver family's old entry points:
//   Style::Adjuster::propagateToDocumentElementAndInitialContainingBlock(Update&, const Document&)   T-P1-adjuster
//   Style::resolveForDocument(const Document&)                                                       T-P1-document
// Explicit and idempotent; called by initializeG4StyleServices(), never from a static initializer.
void initializeResolverRenderServices();

} // namespace WebCore::StyleCompose
