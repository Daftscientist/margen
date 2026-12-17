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
#include "EditingLayout.h"
#include "DocumentEditing.h"
#include "PositionLayout.h"
#include "SelectionGeometry.h"
#include "LayoutBox.h"
#include "LayoutElementBox.h"
#include "RenderedPosition.h"
#include "LocalFrameViewBase.h"
#include "RenderElementInlines.h"
#include "RenderBlockFlow.h"
#if ASSERT_ENABLED
#include "RenderBlock.h"
#endif
#include "RenderObject.h"
#include "RenderObjectInlines.h"
#include <WebCore/RenderObjectStageClients.h>
#include <WebCore/RenderObjectStageState.h>
#include "RenderView.h"
#include "VisibleUnits.h"
#include <wtf/RefCounted.h>
namespace WebCore {
static RenderObjectLayoutAttachmentCounters& attachmentCounters()
{
    static RenderObjectLayoutAttachmentCounters counters;
    return counters;
}
RenderObjectLayoutAttachmentCounters renderObjectLayoutAttachmentCounters() { return attachmentCounters(); }

// Layout::Box holds its renderer only as a RendererHandle, so that the layout tree does not depend on the render tree. This
// attachment is what links a renderer and a box, so it is also the one place that turns the handle back into a renderer.
RenderObject* Layout::Box::rendererForIntegration() const
{
    return static_cast<RenderObject*>(m_renderer.get());
}

RenderElement* Layout::ElementBox::rendererForIntegration() const
{
    return downcast<RenderElement>(Box::rendererForIntegration());
}

// When a box that is still linked is destroyed, it calls this so the renderer drops the attachment (and with it its pointer
// to the box).
static void unlinkRendererFromDestroyedLayoutBox(RendererHandle& renderer)
{
    static_cast<RenderObject&>(renderer).clearLayoutBox();
}

class RenderObjectLayoutAttachment final : public LayoutAttachment, public RefCounted<RenderObjectLayoutAttachment> {
public:
    RenderObjectLayoutAttachment(RenderObject& renderer, Layout::Box& box) : m_renderer(renderer), m_box(box)
    {
        Layout::Box::setRendererUnlinkFunction(unlinkRendererFromDestroyedLayoutBox);
        box.setRendererForIntegration(&renderer);
        ++attachmentCounters().created;
    }
    ~RenderObjectLayoutAttachment() final
    {
        clear();
        ++attachmentCounters().destroyed;
    }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    // Delivered exactly once, by whoever removes the registry entry (the services,
    // or clearLayoutBox() when the services are gone). The renderer holds the
    // attachment until this runs, so "still held" means "not yet notified".
    void willDetach(RenderObject& renderer) final
    {
        Ref protectedThis { *this };
        ++attachmentCounters().detached;
        clear();
        auto& state = *renderer.m_stageState;
        if (state.layoutAttachment.get() == this)
            state.layoutAttachment = nullptr;
    }
    // This compatibility association does not publish a completed snapshot.
    uint64_t publishedGeometryVersion() const final { return 0; }
    bool needsLayout() const final { return !m_renderer || m_renderer->needsLayout(); }
    Layout::Box* box() const { return m_box.get(); }
private:
    void clear()
    {
        // Keep the renderer-side read cache coherent with the association.
        if (auto* renderer = m_renderer.get(); renderer && m_box && renderer->m_stageState->layoutBox == m_box.get())
            renderer->m_stageState->layoutBox = nullptr;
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
void RenderObject::setLayoutBox(Layout::Box& box)
{
    clearLayoutBox();
    Ref<LayoutAttachment> attachment = adoptRef(*new RenderObjectLayoutAttachment(*this, box));
    m_stageState->layoutAttachment = attachment.copyRef();
    m_stageState->layoutBox = &box;
    auto* services = renderStageServices(*this);
    RELEASE_ASSERT_WITH_MESSAGE(services, "Layout box requires an attached layout service");
    m_stageState->layoutServices = services;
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
    return { primaryDirection(start), primaryDirection(end), false };
}

#if PLATFORM(IOS_FAMILY)
static bool areOnSameLine(const SelectionGeometry& a, const SelectionGeometry& b)
{
    if (a.lineNumber() && a.lineNumber() == b.lineNumber())
        return true;

    auto quadA = a.quad();
    auto quadB = b.quad();
    return FloatQuad { quadA.p1(), quadA.p2(), quadB.p2(), quadB.p1() }.isEmpty()
        && FloatQuad { quadA.p4(), quadA.p3(), quadB.p3(), quadB.p4() }.isEmpty();
}
#endif // PLATFORM(IOS_FAMILY)

static void makeBidiSelectionVisuallyContiguousIfNeeded(const SelectionEndpointDirections directions, const SimpleRange& range, Vector<SelectionGeometry>& geometries)
{
#if !PLATFORM(IOS_FAMILY)
    UNUSED_PARAM(directions);
    UNUSED_PARAM(range);
    UNUSED_PARAM(geometries);
#else
    if (!protect(range.startContainer().document())->editing().shouldDrawVisuallyContiguousBidiSelection())
        return;

    FloatPoint selectionStartTop;
    FloatPoint selectionStartBottom;
    FloatPoint selectionEndTop;
    FloatPoint selectionEndBottom;

    auto [start, end] = positionsForRange(range);
    bool flipEndpointsAtStart = false;
    bool flipEndpointsAtEnd = false;

    auto anyGeometryHasSameDirectionAsLine = [&](TextDirection direction) {
        return geometries.containsIf([direction](auto& geometry) {
            return geometry.direction() == direction;
        });
    };

    auto atVisualBoundaryOfBidiRun = [](const Position& position) {
        RenderedPosition renderedPosition { position };
        return renderedPosition.atLeftBoundaryOfBidiRun() || renderedPosition.atRightBoundaryOfBidiRun();
    };

    if (geometries.size() > 1 && directions.isSingleLine && !anyGeometryHasSameDirectionAsLine(directions.firstLine)) {
        flipEndpointsAtStart = atVisualBoundaryOfBidiRun(start);
        flipEndpointsAtEnd = atVisualBoundaryOfBidiRun(end);
    }

    std::optional<SelectionGeometry> startGeometry;
    std::optional<SelectionGeometry> endGeometry;
    for (auto& geometry : geometries) {
        if (!geometry.isHorizontal())
            return;

        bool isRightToLeft = geometry.direction() == TextDirection::RTL;
        if (geometry.containsStart()) {
            selectionStartTop = flipEndpointsAtStart == isRightToLeft ? geometry.quad().p1() : geometry.quad().p2();
            selectionStartBottom = flipEndpointsAtStart == isRightToLeft ? geometry.quad().p4() : geometry.quad().p3();
            startGeometry = { geometry };
        }

        if (geometry.containsEnd()) {
            selectionEndTop = flipEndpointsAtEnd == isRightToLeft ? geometry.quad().p2() : geometry.quad().p1();
            selectionEndBottom = flipEndpointsAtEnd == isRightToLeft ? geometry.quad().p3() : geometry.quad().p4();
            endGeometry = { geometry };
        }
    }

    if (!startGeometry || !endGeometry)
        return;

    unsigned geometryCountOnFirstLine = 0;
    unsigned geometryCountOnLastLine = 0;
    IntRect selectionBoundsOnFirstLine;
    IntRect selectionBoundsOnLastLine;
    geometries.removeAllMatching([&](auto& geometry) {
        if (geometry.containsStart() || areOnSameLine(*startGeometry, geometry)) {
            selectionBoundsOnFirstLine.uniteIfNonZero(geometry.rect());
            geometryCountOnFirstLine++;
            return true;
        }

        if (geometry.containsEnd() || areOnSameLine(*endGeometry, geometry)) {
            selectionBoundsOnLastLine.uniteIfNonZero(geometry.rect());
            geometryCountOnLastLine++;
            return true;
        }

        // Keep selection geometries that lie in the interior of the selection.
        return false;
    });

    if (areOnSameLine(*startGeometry, *endGeometry)) {
        // For a single line selection, simply merge the end into the start and remove other selection geometries on the same line.
        startGeometry->setQuad({ selectionStartTop, selectionEndTop, selectionEndBottom, selectionStartBottom });
        startGeometry->setContainsEnd(true);
        geometries.append(WTF::move(*startGeometry));
        return;
    }

    auto makeSelectionQuad = [](const Position& position, const IntRect& selectionBounds, bool caretIsOnVisualLeftEdge) -> FloatQuad {
        VisiblePosition visiblePosition { position };
        RenderedPosition renderedPosition { position };
        auto boundingRect = selectionBounds;
        boundingRect.uniteIfNonZero(caretIsOnVisualLeftEdge
            ? renderedPosition.rightBoundaryOfBidiRun(0).absoluteRect(CaretRectMode::ExpandToEndOfLine)
            : renderedPosition.leftBoundaryOfBidiRun(0).absoluteRect(CaretRectMode::ExpandToEndOfLine));
        auto caretRect = visiblePosition.absoluteCaretBounds();
        auto rectOnLeftEdge = caretIsOnVisualLeftEdge ? caretRect : boundingRect;
        auto rectOnRightEdge = caretIsOnVisualLeftEdge ? boundingRect : caretRect;
        return {
            rectOnLeftEdge.minXMinYCorner(),
            rectOnRightEdge.maxXMinYCorner(),
            rectOnRightEdge.maxXMaxYCorner(),
            rectOnLeftEdge.minXMaxYCorner(),
        };
    };

    startGeometry->setDirection(directions.firstLine);
    startGeometry->setQuad(makeSelectionQuad(start, selectionBoundsOnFirstLine, directions.firstLine == TextDirection::LTR));
    endGeometry->setDirection(directions.lastLine);
    endGeometry->setQuad(makeSelectionQuad(end, selectionBoundsOnLastLine, directions.lastLine == TextDirection::RTL));
    geometries.appendList({ WTF::move(*startGeometry), WTF::move(*endGeometry) });
#endif
}

class IntegratedRenderObjectLayout final : public RenderObjectLayoutClient, public RefCounted<IntegratedRenderObjectLayout> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    SelectionEndpointDirections selectionEndpointDirections(const SimpleRange& range) final { return computeSelectionEndpointDirections(range); }
    void makeBidiSelectionVisuallyContiguousIfNeeded(SelectionEndpointDirections d, const SimpleRange& r, Vector<SelectionGeometry>& g) final { WebCore::makeBidiSelectionVisuallyContiguousIfNeeded(d, r, g); }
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
    // Delivered through the typed family lifecycle whether or not the base layout
    // client is installed. Also runs for live renderers on detachService(Layout):
    // the line layout is released without marking anything for relayout, because
    // the layout service itself is gone.
    void willDetachRenderer(RenderObject& renderer) final
    {
        // LineLayout::~LineLayout reads the root box reverse association and
        // tears down its formatting state. Finish it before detaching the box.
        if (auto* flow = dynamicDowncast<RenderBlockFlow>(renderer))
            flow->detachLineLayout();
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
