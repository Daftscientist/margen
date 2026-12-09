// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "StyleRenderInputs.h"

namespace WebCore {

class Document;
struct Styleable;

namespace StyleCompose {

// G4 P1 (stylecompose), P11b: the live producers of the resolver family's renderer facts. They read the document's
// current render view and renderers when asked and copy the facts out (never a renderer pointer); the document's
// services (StyleScopeInvalidationAdapter) answer the lower providers' operations with them. There is no installed,
// process-wide service object.

// renderer()-derived facts of an element or pseudo-element: kind (nullopt when it has no renderer), the style its renderer
// holds (renderer->style()) and its parent renderer's, and the replaced / out-of-flow flags. Style pointers are borrowed
// until the next style or layout change.
Style::StyleElementRenderFacts liveElementFacts(const Styleable&);
// The document-wide view facts: the four viewport sizes, zoom/scale/printing/pagination, the initial containing block's
// writing mode and style. Without a render view only the environment facts are present.
Style::StyleViewportInputs liveViewportInputs(const Document&);
// Author style sheets changed: refresh the render view style's font cascade with the document's font selector (a no-op
// without a render view).
void liveUpdateRenderViewFontCascade(const Document&);

} // namespace StyleCompose
} // namespace WebCore
