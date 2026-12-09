// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "StyleQueryFactsAdapter.h"

#include "ContainerNodeInlines.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "Element.h"
#include "ElementInlines.h"
#include "RenderBox.h"
#include "RenderBoxInlines.h"
#include "RenderElement.h"
#include "RenderElementInlines.h"
#include "RenderLayerCompositor.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "StyleAnchorSessionAdapter.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleResolutionContexts.h"
#include "StyleResolver.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore::StyleQueryFactsAdapter {

namespace {

// The live box tree behind the length contexts and the query evaluators. Stateless.
class LiveQueryFactsServices final : public Style::QueryFactsServices {
public:
    // The view facts have one producer: the resolver family's (G4 P1). The sizes, the view's presence, the page zoom
    // and the render view style are what the old code read from the RenderView.
    Style::StyleViewportInputs viewportInputs(const Document& document) const final
    {
        return Style::resolverRenderServices().viewportInputs(document);
    }

    // The old size-feature path, split at its early exits: no renderer -> hasRenderer=false; a renderer that is not a
    // box -> no content box; a box -> its content box, parent and containment facts. Nothing here forces layout.
    Style::ContainerQueryFacts containerFacts(const Element& element) const final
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
        facts.contentBoxSize = box->contentBoxSize();
        facts.contentBoxLogicalWidth = box->contentBoxLogicalWidth();
        facts.contentBoxLogicalHeight = box->contentBoxLogicalHeight();
        return facts;
    }

    Style::QueryBoxStyles boxStyles(const Element& element) const final
    {
        Style::QueryBoxStyles styles;
        CheckedPtr renderer = element.renderer();
        if (!renderer)
            return styles;
        styles.style = &renderer->style();
        if (CheckedPtr parent = renderer->parent())
            styles.parentStyle = &parent->style();
        return styles;
    }

    bool canRender3DTransforms(const Document& document) const final
    {
        CheckedPtr view = renderViewOf(document);
        return view && view->compositor().canRender3DTransforms();
    }

    // Each call builds its own synchronous geometry context (P4), so a second anchor lookup never reuses a rectangle.
    std::optional<double> evaluateAnchor(Style::BuilderState& state, std::optional<Style::ScopedName> name, Variant<CSSValueID, double> side) const final
    {
        return StyleCompose::StyleAnchorSessionAdapter::evaluate(state, WTF::move(name), WTF::move(side));
    }

    std::optional<double> evaluateAnchorSize(Style::BuilderState& state, std::optional<Style::ScopedName> name, std::optional<Style::AnchorSizeDimension> dimension) const final
    {
        return StyleCompose::StyleAnchorSessionAdapter::evaluateSize(state, WTF::move(name), dimension);
    }
};

const LiveQueryFactsServices& liveQueryFactsServices()
{
    static NeverDestroyed<LiveQueryFactsServices> services;
    return services.get();
}

} // namespace

void initializeQueryFactsServices()
{
    // Idempotent for the live services; anything else installed (a decorator, a stub) is a bootstrap-order error.
    auto* previous = Style::setQueryFactsServices(&liveQueryFactsServices());
    RELEASE_ASSERT(!previous || previous == &liveQueryFactsServices());
}

} // namespace WebCore::StyleQueryFactsAdapter
