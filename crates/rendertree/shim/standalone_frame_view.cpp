// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "standalone_frame_view.h"

#include "DocumentInlines.h"
#include "RenderTreeAsText.h"
#include "RenderView.h"
#include "RenderViewOf.h"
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
    if (auto* environment = m_document->styleEnvironment())
        setFrameRect({ { }, environment->layoutSizeForMediaQueries() });
}

void StandaloneFrameView::writeRenderTreeAsText(TextStream& stream, OptionSet<RenderAsTextFlag> behavior)
{
    if (auto* view = m_host.renderView())
        stream << externalRepresentation(*view, behavior);
}

} // namespace WebCore
