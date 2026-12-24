// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "StyleRenderInputs.h"

namespace WebCore {

class Document;
class Element;

namespace StyleQueryFactsAdapter {

// G4 P2 (T-P2-context), P11b: the live producers of the facts the length-resolution contexts and the media/container/if()
// query evaluators consume. They read the live box tree and copy the facts out; the document's services
// (stylecompose/StyleScopeInvalidationAdapter) answer the lower provider's operations with them. Stateless: every answer
// is read when it is asked, as the inline reads they replace did. There is no installed, process-wide service object.

// The principal-box facts of an element asked as a query container or container-unit candidate. The old size-feature path,
// split at its early exits: no renderer -> hasRenderer=false; a renderer that is not a box -> no content box; a box -> its
// content box, parent and containment facts. Nothing here forces layout.
Style::ContainerQueryFacts containerFacts(const Element&);

// media transform-3d: whether the view's compositor can render 3D transforms. RenderView::layerTreeCompositor() creates the
// compositor on first use when a paint service is installed; false when none is, because then nothing composites the view.
bool canRender3DTransforms(const Document&);

} // namespace StyleQueryFactsAdapter
} // namespace WebCore
