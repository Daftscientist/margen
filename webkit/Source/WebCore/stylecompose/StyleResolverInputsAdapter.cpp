// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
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
    CheckedPtr renderer = StyleableRenderAdapter::renderer(styleable);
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
    StyleViewportInputs inputs;
    // A document without a host has no style environment and no render view: the neutral defaults stand.
    if (auto* environment = document.styleEnvironment()) {
        inputs.pageZoomFactor = environment->pageZoomFactor();
        inputs.frameScaleFactor = environment->frameScaleFactor();
        inputs.paginated = environment->viewPagination().mode != PaginationMode::Unpaginated;
    }
    inputs.deviceScaleFactor = document.deviceScaleFactor();
    inputs.printing = document.printing();

    CheckedPtr renderView = document.renderView();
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
    if (CheckedPtr renderView = document.renderView())
        renderView->style().fontCascade().update(protect(document)->fontSelector());
}

} // namespace WebCore::StyleCompose
