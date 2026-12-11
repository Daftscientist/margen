// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "RenderViewOf.h"
#include "StyleResolverInputsAdapter.h"

#include "CSSFontSelector.h"
#include "ContainerNodeInlines.h"
#include "DocumentInlines.h"
#include "Element.h"
#include "ElementInlines.h"
#include "FontCascade.h"
#include "HTMLBodyElement.h"
#include "Pagination.h"
#include "RenderBoxInlines.h"
#include "RenderElement.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "StyleAdjuster.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleEnvironment.h"
#include "StyleResolver.h"
#include "StyleScopeInvalidationServices.h"
#include "StyleableRenderAdapter.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore::StyleCompose {

using namespace Style;

namespace {

StyleBoxKind boxKindFor(const RenderObject& renderer)
{
    if (renderer.isRenderText())
        return StyleBoxKind::Text;
    if (renderer.isRenderSVGModelObject() || renderer.isLegacyRenderSVGModelObject() || renderer.isRenderSVGRoot() || renderer.isLegacyRenderSVGRoot() || renderer.isRenderSVGBlock())
        return StyleBoxKind::SVG;
    if (renderer.isRenderBox())
        return StyleBoxKind::Box;
    if (renderer.isRenderInline())
        return StyleBoxKind::Inline;
    return StyleBoxKind::Other;
}

} // namespace

StyleElementRenderFacts liveElementFacts(const Styleable& styleable)
{
    StyleElementRenderFacts facts;
    CheckedPtr renderer = RenderingIntegration::StyleableRenderAdapter::renderer(styleable);
    if (!renderer)
        return facts;
    facts.kind = boxKindFor(*renderer);
    facts.currentStyle = &renderer->style();
    if (CheckedPtr parent = renderer->parent())
        facts.parentBoxStyle = &parent->style();
    facts.isReplaced = renderer->isRenderReplaced();
    facts.isOutOfFlowPositioned = renderer->isOutOfFlowPositioned();
    return facts;
}

StyleViewportInputs liveViewportInputs(const Document& document)
{
    // The environment facts are the lower ones (what the document answered before it had render state); the render view adds
    // its own. A document without a host or a view keeps the neutral defaults.
    auto inputs = environmentViewportInputs(document);

    CheckedPtr renderView = renderViewOf(document);
    if (!renderView)
        return inputs;
    inputs.hasActiveRenderView = true;
    inputs.defaultViewportSize = renderView->sizeForCSSDefaultViewportUnits();
    inputs.smallViewportSize = renderView->sizeForCSSSmallViewportUnits();
    inputs.largeViewportSize = renderView->sizeForCSSLargeViewportUnits();
    inputs.dynamicViewportSize = renderView->sizeForCSSDynamicViewportUnits();
    inputs.rootWritingMode = renderView->writingMode();
    inputs.renderViewStyle = &renderView->style();
    return inputs;
}

void liveUpdateRenderViewFontCascade(const Document& document)
{
    if (CheckedPtr renderView = renderViewOf(document))
        renderView->style().fontCascade().update(protect(document)->fontSelector());
}

} // namespace WebCore::StyleCompose
