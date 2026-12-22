// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "RenderViewOf.h"
#include "StyleResolutionSessionAssembly.h"

#include "ContainerNodeInlines.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "Element.h"
#include "PseudoElement.h"
#include "RenderElement.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "StyleComputedStyle.h"
#include "StyleResolutionResult.h"
#include "StyleResolverInputsAdapter.h"
#include "StyleScopeInvalidationServices.h"
#include "StyleTheme.h"

namespace WebCore::StyleCompose {

using namespace Style;

namespace {

ResolutionSession::ClientFactory s_clientFactory;
ResolutionSession::Statistics s_statistics;

} // namespace

LiveInvalidationClient::LiveInvalidationClient(Document& document)
    : m_document(document)
{
}

void LiveInvalidationClient::applyInvalidations(std::span<const StyleInvalidation> invalidations)
{
    for (auto& invalidation : invalidations) {
        RefPtr element = invalidation.identity.element;
        if (element && invalidation.identity.pseudoElementIdentifier)
            element = element->pseudoElementIfExists(*invalidation.identity.pseudoElementIdentifier);
        if (!element)
            continue;
        if (invalidation.reasons.contains(StyleInvalidationReason::Layout)) {
            if (auto* renderer = element->renderer())
                renderer->setNeedsLayout();
        }
        if (invalidation.reasons.contains(StyleInvalidationReason::Style))
            element->invalidateStyle();
    }
}

void LiveInvalidationClient::requestStylePass(OptionSet<StyleInvalidationReason>)
{
    m_document->scheduleStyleRecalc();
}

void LiveInvalidationClient::publishRootStyleChanges(const StyleRootStyleChanges& changes)
{
    if (changes.initialContainingBlockUpdate) {
        if (auto* view = renderViewOf(m_document.get()))
            view->setStyle(ComputedStyle::clone(*changes.initialContainingBlockUpdate));
    }
}

void LiveInvalidationClient::updateRenderViewFontCascade()
{
    liveUpdateRenderViewFontCascade(m_document);
}

ResolutionSession::ClientFactory ResolutionSession::setClientFactory(ClientFactory factory)
{
    return std::exchange(s_clientFactory, factory);
}

ResolutionSession::Statistics ResolutionSession::statistics()
{
    return s_statistics;
}

static std::unique_ptr<StyleInvalidationClient> createClient(Document& document)
{
    if (s_clientFactory)
        return s_clientFactory(document);
    return std::make_unique<LiveInvalidationClient>(document);
}

ResolutionSession::ResolutionSession(Document& document, StyleAnchorPositionedStates& anchorPositionedStates)
    : m_document(document)
    , m_client(createClient(document))
    , m_inputs { .generation = 0, .viewport = documentStyleServices(document).viewportInputs(0) }
    , m_lower { m_inputs, documentStyleServices(document), *m_client, defaultStyleTheme(), anchorPositionedStates }
{
    ++s_statistics.sessionsAssembled;
}

ResolutionSession::~ResolutionSession() = default;

void ResolutionSession::refresh()
{
    ++s_statistics.refreshes;
    m_inputs.generation++;
    m_inputs.viewport = m_lower.facts.viewportInputs(m_inputs.generation);
}

} // namespace WebCore::StyleCompose
