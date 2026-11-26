// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
// Document members that are page-runtime behaviour (frame binding, loader, navigation, page state).
// They stay Document members; only the translation unit is in the page layer, so dom/Document.cpp
// does not include page-runtime headers. The page-layer compatibility accessors declared in Document.h
// (window(), existingAXObjectCache(), axObjectCache(), the LocalFrame* constructor) are defined here too.
#include "config.h"
#include "Document.h"

#include "AXObjectCache.h"
#include "CachedFrame.h"
#include "DocumentInlines.h"
#include "FrameDestructionObserverInlines.h"
#include "LocalDOMWindow.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "LocalFrameView.h"

namespace WebCore {

Document::Document(LocalFrame* frame, const Settings& settings, const URL& url, DocumentClasses documentClasses, OptionSet<ConstructionFlag> constructionFlags, std::optional<ScriptExecutionContextIdentifier> identifier)
    : Document(HostConstruction { }, frame ? &frame->services() : nullptr, settings, url, documentClasses, constructionFlags, identifier)
{
}

LocalDOMWindow* Document::window() const
{
    return static_cast<LocalDOMWindow*>(m_window.get());
}

AXObjectCache* Document::existingAXObjectCache() const
{
    return static_cast<AXObjectCache*>(axSink());
}

AXObjectCache* Document::axObjectCache() const
{
    return static_cast<AXObjectCache*>(ensureAXSink());
}

void Document::attachToCachedFrame(CachedFrameBase& cachedFrame)
{
    RELEASE_ASSERT(cachedFrame.document() == this);
    ASSERT(cachedFrame.view());
    ASSERT(m_backForwardCacheState == Document::InBackForwardCache);
    if (CheckedPtr localFrameView = dynamicDowncast<LocalFrameView>(cachedFrame.view())) {
        Ref frame = localFrameView->frame();
        bindToHost(&frame->services());
        attachToHost(frame->services());
    }
}

Ref<Document> Document::createNonRenderedPlaceholder(LocalFrame& frame, const URL& url)
{
    auto document = adoptRef(*new Document(&frame, frame.settings(), url, { }, { ConstructionFlag::NonRenderedPlaceholder }));
    document->addToContextsMap();
    return document;
}

void Document::detachFromCachedFrame(CachedFrameBase& cachedFrame)
{
    ASSERT_UNUSED(cachedFrame, cachedFrame.view());
    RELEASE_ASSERT(cachedFrame.document() == this);
    ASSERT(frame() == &cachedFrame.view()->frame());
    ASSERT(m_backForwardCacheState == Document::InBackForwardCache);
    detachFromFrame();
}

} // namespace WebCore
