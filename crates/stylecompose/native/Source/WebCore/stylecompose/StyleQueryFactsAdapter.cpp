// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "RenderViewOf.h"
#include "StyleQueryFactsAdapter.h"

#include "ContainerNodeInlines.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "Element.h"
#include "ElementInlines.h"
#include "LayerTreeCompositor.h"
#include "RenderBox.h"
#include "RenderBoxInlines.h"
#include "RenderElement.h"
#include "RenderElementInlines.h"
#include "RenderObjectInlines.h"
#include "RenderStageServices.h"
#include "RenderView.h"
#include "StyleComputedStyle+GettersInlines.h"

namespace WebCore::StyleQueryFactsAdapter {

Style::ContainerQueryFacts containerFacts(const Element& element)
{
    Style::ContainerQueryFacts facts;
    CheckedPtr renderer = element.renderer();
    if (!renderer)
        return facts;
    facts.hasRenderer = true;
    facts.writingMode = renderer->writingMode();
    facts.absoluteZoom = renderer->style().usedZoom();

    CheckedPtr box = dynamicDowncast<RenderBox>(renderer.get());
    if (!box)
        return facts;
    facts.hasParent = !!box->parent();
    facts.hasEligibleContainmentForSizeQuery = box->hasEligibleContainmentForSizeQuery();
    // A tree composed without a layout engine never gives a box a size: a size query against it is unknown, not a query
    // against an empty box.
    if (layoutServiceNeverInstalled(*box))
        return facts;
    facts.contentBoxSize = box->contentBoxSize();
    facts.contentBoxLogicalWidth = box->contentBoxLogicalWidth();
    facts.contentBoxLogicalHeight = box->contentBoxLogicalHeight();
    return facts;
}

bool canRender3DTransforms(const Document& document)
{
    CheckedPtr view = renderViewOf(document);
    auto* compositor = view ? view->layerTreeCompositor() : nullptr;
    return compositor && compositor->canRender3DTransforms();
}

} // namespace WebCore::StyleQueryFactsAdapter
