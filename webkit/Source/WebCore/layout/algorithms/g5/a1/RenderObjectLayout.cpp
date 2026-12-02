/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 *           (C) 2000 Dirk Mueller (mueller@kde.org)
 *           (C) 2004 Allan Sandfeld Jensen (kde@carewolf.com)
 * Copyright (C) 2004-2024 Apple Inc. All rights reserved.
 * Copyright (C) 2009 Google Inc. All rights reserved.
 * Copyright (C) 2009 Torch Mobile Inc. All rights reserved. (http://www.torchmobile.com/)
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 */

#include "config.h"

#include "Editing.h"
#include "LayoutBox.h"
#include "RenderedPosition.h"
#include "LocalFrameViewBase.h"
#include "RenderElementInlines.h"
#if ASSERT_ENABLED
#include "RenderBlock.h"
#endif
#include "RenderObject.h"
#include "RenderObjectInlines.h"
#include <WebCore/RenderObjectStageState.h>
#include "RenderView.h"
#include "VisibleUnits.h"
#include <wtf/RefCounted.h>
namespace WebCore {
class RenderObjectLayoutAttachment final : public LayoutAttachment, public RefCounted<RenderObjectLayoutAttachment> {
public:
    RenderObjectLayoutAttachment(RenderObject& renderer, Layout::Box& box) : m_renderer(renderer), m_box(box)
    { box.setRendererForIntegration(&renderer); }
    ~RenderObjectLayoutAttachment() final { clear(); }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetach(RenderObject&) final { clear(); }
    // This compatibility association does not publish a completed snapshot.
    uint64_t publishedGeometryVersion() const final { return 0; }
    bool needsLayout() const final { return !m_renderer || m_renderer->needsLayout(); }
    Layout::Box* box() const { return m_box.get(); }
private:
    void clear()
    {
        if (m_box) {
            ASSERT(m_box->rendererForIntegration() == m_renderer.get());
            m_box->setRendererForIntegration(nullptr);
            m_box = nullptr;
        }
        // A retained attachment must never expose a dead or reused renderer.
        m_renderer = nullptr;
    }
    SingleThreadWeakPtr<RenderObject> m_renderer;
    CheckedPtr<Layout::Box> m_box;
};
Layout::Box* RenderObject::layoutBox()
{
    auto* attachment = static_cast<RenderObjectLayoutAttachment*>(m_stageState->layoutAttachment.get());
    return attachment ? attachment->box() : nullptr;
}
const Layout::Box* RenderObject::layoutBox() const
{
    return const_cast<RenderObject*>(this)->layoutBox();
}
void RenderObject::setLayoutBox(Layout::Box& box)
{
    clearLayoutBox();
    Ref<LayoutAttachment> attachment = adoptRef(*new RenderObjectLayoutAttachment(*this, box));
    m_stageState->layoutAttachment = attachment.copyRef();
    auto* services = renderStageServices(*this);
    RELEASE_ASSERT_WITH_MESSAGE(services, "Layout box requires an attached layout service");
    RELEASE_ASSERT(services->attachLayout(*this, WTF::move(attachment)) == RenderStageStatus::Ok);
}
void RenderObject::scheduleLayoutImplementation(RenderElement* layoutRoot)
{
    if (auto* renderView = dynamicDowncast<RenderView>(layoutRoot))
        return protect(renderView->layoutContext())->scheduleLayout();

    if (layoutRoot && layoutRoot->isRooted())
        protect(layoutRoot->view().frameView().layoutContext())->scheduleSubtreeLayout(*layoutRoot);
}

static SelectionEndpointDirections computeSelectionEndpointDirections(const SimpleRange& range)
{
    auto [start, end] = positionsForRange(range);
    if (inSameLine(start, end)) {
        auto direction = primaryDirectionForSingleLineRange(start, end);
        return { direction, direction, true };
    }
    return { start.primaryDirection(), end.primaryDirection(), false };
}

class IntegratedRenderObjectLayout final : public RenderObjectLayoutClient, public RefCounted<IntegratedRenderObjectLayout> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    SelectionEndpointDirections selectionEndpointDirections(const SimpleRange& range) final { return computeSelectionEndpointDirections(range); }
#if ASSERT_ENABLED
    void didClearNeedsLayout(RenderObject& renderer) final
    {
        if (auto* block = dynamicDowncast<RenderBlock>(renderer)) {
            if (auto* descendants = block->outOfFlowBoxes()) {
                for (auto& descendant : *descendants)
                    ASSERT(!descendant.needsLayout());
            }
        }
    }
#endif
    void willDetachRenderer(RenderObject& renderer) final
    {
        renderer.clearLayoutBox();
        renderer.m_stageState->layout.reset();
    }
    void scheduleLayout(RenderObject& r, RenderElement* root) final { r.scheduleLayoutImplementation(root); }
};
void installRenderObjectLayoutFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderObjectLayoutClient>(adoptRef(*new IntegratedRenderObjectLayout), RenderStageKind::Layout) == RenderStageStatus::Ok);
}
} // namespace WebCore
