// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "RenderDocumentExtension.h"

#include "ContainerNodeInlines.h"
#include "ContentVisibilityDocumentState.h"
#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "DocumentUpdateDriver.h"
#include "PseudoClassChangeInvalidation.h"
#include "RenderView.h"
#include "SecurityOrigin.h"
#include "ViewTransition.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderDocumentExtension);

static RenderDocumentExtension::Initializer extensionInitializer { nullptr };

void RenderDocumentExtension::setInitializer(Initializer initializer)
{
    extensionInitializer = initializer;
}

RenderDocumentExtension::RenderDocumentExtension(Document& document)
{
    if (extensionInitializer)
        extensionInitializer(*this, document);
}

RenderDocumentExtension::~RenderDocumentExtension() = default;

RenderDocumentExtension& RenderDocumentExtension::ensure(Document& document)
{
    auto* value = document.ensureExtension(DocumentExtensionSlot::Render);
    RELEASE_ASSERT(value);
    return static_cast<RenderDocumentExtension&>(*value);
}

RenderView* renderViewOf(const Document& document)
{
    auto* state = static_cast<RenderDocumentExtension*>(document.extension(DocumentExtensionSlot::Render));
    return state ? state->renderView.get() : nullptr;
}

ContentVisibilityDocumentState& Document::contentVisibilityDocumentState()
{
    // The state is dom-owned (m_contentVisibilityDocumentState); the first use still creates the render extension, as before.
    RenderDocumentExtension::ensure(*this);
    if (!m_contentVisibilityDocumentState)
        m_contentVisibilityDocumentState = makeUnique<ContentVisibilityDocumentState>();
    return *m_contentVisibilityDocumentState;
}

void Document::setActiveViewTransition(RefPtr<ViewTransition>&& viewTransition)
{
    std::optional<Style::PseudoClassChangeInvalidation> activeViewTransitionInvalidation;
    std::optional<Style::PseudoClassChangeInvalidation> activeViewTransitionTypeInvalidation;
    if (RefPtr documentElement = this->documentElement()) {
        activeViewTransitionInvalidation.emplace(*documentElement, CSSSelector::PseudoClass::ActiveViewTransition, !!viewTransition);
        activeViewTransitionTypeInvalidation.emplace(*documentElement, CSSSelector::PseudoClass::ActiveViewTransitionType, Style::PseudoClassChangeInvalidation::AnyValue);
    }

    clearRenderingIsSuppressedForViewTransition();
    RenderDocumentExtension::ensure(*this); // the first transition creates the render extension, as before
    bool hadViewTransition = !!m_activeViewTransition;
    m_activeViewTransition = WTF::move(viewTransition);
    bool hasViewTransition = !!m_activeViewTransition;
    if (hadViewTransition != hasViewTransition)
        DOMLayerRegistry::style().updateDriver(*this).viewTransitionStateChanged(hasViewTransition);
}

} // namespace WebCore
