// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "StandaloneFrameView.h"

#include "DocumentInlines.h"
#include "LocalFrameViewLayoutContext.h"
#include "RenderObjectInlines.h"
#include "RenderTreeAsText.h"
#include "RenderView.h"
#include "RenderViewOf.h"
#include "ScrollableArea.h"
#include "StyleEnvironment.h"
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/TextStream.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(StandaloneFrameView);

RenderView* StandaloneFrameViewHost::renderView() const
{
    return renderViewOf(m_document.get());
}

float StandaloneFrameViewHost::pageZoomFactor() const
{
    auto* environment = m_document->styleEnvironment();
    return environment ? environment->pageZoomFactor() : 1;
}

float StandaloneFrameViewHost::deviceScaleFactor() const
{
    auto* environment = m_document->styleEnvironment();
    return environment ? environment->deviceScaleFactor() : 1;
}

LayoutRect StandaloneFrameViewHost::layoutViewportRectIncludingObscuredInsets() const
{
    auto* environment = m_document->styleEnvironment();
    return environment ? LayoutRect { environment->layoutViewportRect() } : LayoutRect { };
}

void StandaloneFrameViewHost::adjustViewSize()
{
    RefPtr frameView = m_document->frameView();
    CheckedPtr view = renderView();
    if (!frameView || !view)
        return;
    IntRect documentRect = view->documentRect();
    // This host answers for one kind of view only.
    static_cast<StandaloneFrameView&>(*frameView).setDocumentRect(documentRect);
}

void StandaloneFrameViewHost::didLayout(SingleThreadWeakPtr<RenderElement>, bool canDeferUpdateLayerPositions)
{
    if (RefPtr frameView = m_document->frameView())
        frameView->layoutContext().didLayout(canDeferUpdateLayerPositions);
}

// For the boxes that scroll (`overflow: scroll`), as every browser window answers.
void StandaloneFrameViewHost::ensureScrollbarsController(ScrollableArea& area, bool update) const
{
    if (!update)
        area.ScrollableArea::createScrollbarsController();
}

StandaloneFrameView::StandaloneFrameView(Document& document)
    : m_document(document)
    , m_host(document)
{
    // The view is clipped to its viewport and nothing moves it, so it never needs a scrollbar.
    setCanHaveScrollbars(false);
    updateViewportSize();
}

void StandaloneFrameView::updateViewportSize()
{
    auto* environment = m_document->styleEnvironment();
    if (!environment)
        return;
    auto sizeBefore = frameRect().size();
    setFrameRect({ { }, environment->layoutSizeForMediaQueries() });

    if (CheckedPtr view = m_host.renderView(); view && frameRect().size() != sizeBefore)
        view->setNeedsLayout();
}

void StandaloneFrameView::setDocumentRect(const IntRect& rect)
{
    setScrollOrigin(IntPoint(-rect.x(), -rect.y()), false, false);
    setContentsSize(rect.size());
}

void StandaloneFrameView::writeRenderTreeAsText(TextStream& stream, OptionSet<RenderAsTextFlag> behavior)
{
    if (auto* view = m_host.renderView())
        stream << externalRepresentation(*view, behavior);
}

} // namespace WebCore
