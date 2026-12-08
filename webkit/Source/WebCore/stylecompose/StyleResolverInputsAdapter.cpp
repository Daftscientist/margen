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
#include "StyleResolveForDocument.h"
#include "StyleResolver.h"
#include "StyleUpdate.h"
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

// The live box tree behind the resolver family's D1 inputs. Stateless: every answer is read from the document's
// current render view and renderers at the moment it is asked, as the old code did, and copied out.
class LiveResolverRenderServices final : public ResolverRenderServices {
public:
    // Only the fields the resolver family consumes are produced: kind, the renderer's own style and the flags that
    // are plain renderer reads. parentBoxStyle, hasEligibleContainment and staticPosition belong to their consumers
    // (container queries and out-of-flow layout) and stay unset here.
    StyleElementRenderFacts elementFacts(const Element& element) const final
    {
        StyleElementRenderFacts facts;
        CheckedPtr renderer = element.renderer();
        if (!renderer)
            return facts;
        facts.kind = boxKindFor(*renderer);
        facts.currentStyle = &renderer->style();
        facts.isReplaced = renderer->isRenderReplaced();
        facts.isOutOfFlowPositioned = renderer->isOutOfFlowPositioned();
        return facts;
    }

    // Produces the view sizes, the zoom/scale/printing/pagination environment and the initial containing block's
    // writing mode and style. Layout/media sizes, text zoom and the container-query inputs are not produced here.
    StyleViewportInputs viewportInputs(const Document& document) const final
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

    void updateRenderViewFontCascade(const Document& document) const final
    {
        if (CheckedPtr renderView = document.renderView())
            renderView->style().fontCascade().update(protect(document)->fontSelector());
    }
};

const LiveResolverRenderServices& liveResolverRenderServices()
{
    static NeverDestroyed<LiveResolverRenderServices> services;
    return services.get();
}

} // namespace

void initializeResolverRenderServices()
{
    // Idempotent for the live services; anything else installed (a decorator, a stub) is a bootstrap-order error.
    auto* previous = setResolverRenderServices(&liveResolverRenderServices());
    RELEASE_ASSERT(!previous || previous == &liveResolverRenderServices());
}

} // namespace WebCore::StyleCompose

namespace WebCore::Style {

// T-P1-adjuster: reads the pending Update and the live box tree, runs the lower calculation and records its changes in
// the Update in the order the old function did (initial containing block first, then the document element).
void Adjuster::propagateToDocumentElementAndInitialContainingBlock(Update& update, const Document& document)
{
    RefPtr body = document.body();
    auto* bodyStyle = body ? update.elementStyle(*body) : nullptr;
    auto* documentElementStyle = update.elementStyle(*document.documentElement());

    if (!documentElementStyle)
        return;

    auto viewport = resolverRenderServices().viewportInputs(document);
    // Installing the detached services over a living render tree is an error: fail loudly rather than skip the propagation.
    RELEASE_ASSERT(viewport.hasActiveRenderView && viewport.rootWritingMode && viewport.renderViewStyle);

    auto changes = computeRootPropagation({
        *documentElementStyle,
        bodyStyle,
        *viewport.rootWritingMode,
        *viewport.renderViewStyle,
        document.styleEnvironment()->viewPagination().mode
    });

    if (changes.initialContainingBlockUpdate)
        update.addInitialContainingBlockUpdate(WTF::move(changes.initialContainingBlockUpdate));

    if (changes.documentElement) {
        auto* documentElementUpdate = update.elementUpdate(*document.documentElement());
        if (!documentElementUpdate) {
            update.addElement(protect(*document.documentElement()), nullptr, { Style::ComputedStyle::clonePtr(*documentElementStyle) });
            documentElementUpdate = update.elementUpdate(*document.documentElement());
        }
        documentElementUpdate->style->setWritingMode(changes.documentElement->writingMode);
        documentElementUpdate->style->setDirection(changes.documentElement->direction);
        documentElementUpdate->changes.add(Change::Inherited);
    }
}

// T-P1-document: the lower style, then the renderer application: a paginated view with a multi-column flow takes its
// column progression from the new style (the old function did this between setting the columns and the font).
ComputedStyle resolveForDocument(const Document& document)
{
    ASSERT(document.hasLivingRenderTree());

    auto documentStyle = resolveDocumentStyle(document);

    if (document.styleEnvironment()->viewPagination().mode != PaginationMode::Unpaginated) {
        CheckedRef renderView = *document.renderView();
        if (renderView->multiColumnFlow())
            renderView->updateColumnProgressionFromStyle(documentStyle);
    }

    return documentStyle;
}

} // namespace WebCore::Style
