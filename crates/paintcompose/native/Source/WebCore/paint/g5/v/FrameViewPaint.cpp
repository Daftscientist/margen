/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 *           (C) 2000 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2004-2024 Apple Inc. All rights reserved.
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
 */

// G5 V (paint stage): the paint-facing half of the view model.
//
// These are the original bodies, moved unchanged out of rendering/RenderView.cpp and
// rendering/LocalFrameViewBase.cpp: the RenderView paint entries and root background, the frame view paint
// entry with its painting state, and the per-view paint state (the image quality controller). RenderView and
// LocalFrameViewBase reach them only through FrameViewPaintClient.
//
// Everything that reaches a layer compositor, a layer backing or the page's tiled backing goes through the
// tree's compositing client (PaintCompositingClient); its integrated implementation, with the per-view
// compositor, is paint/compose/IntegratedCompositing.cpp.

#include "config.h"
#include <WebCore/FrameViewStageClients.h>

#include "AccessibilityRegionContext.h"
#include "ContainerNodeInlines.h"
#include "Document.h"
#include "DocumentHost.h"
#include "Element.h"
#include "FrameViewHost.h"
#include "GraphicsContext.h"
#include "MemoryCache.h"
#include "HTMLFrameOwnerElement.h"
#include "ImageQualityController.h"
#include "LocalFrameViewBase.h"
#include "Logging.h"
#include "PaintInfo.h"
#include <WebCore/PaintCompositingClient.h>
#include "RenderBoxInlines.h"
#include "RenderElementInlines.h"
#include "RenderLayer.h"
#include "RenderLayerInlines.h"
#include "RenderLayerScrollableArea.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "Settings.h"
#include "StyleComputedStyle+GettersInlines.h"
#include <wtf/RefCounted.h>

namespace WebCore {

static FrameViewPaintCounters& paintCounters()
{
    static FrameViewPaintCounters counters;
    return counters;
}
FrameViewPaintCounters frameViewPaintCounters() { return paintCounters(); }

// The compositing client of the tree that `view` belongs to, or null when it has none. The view's document
// finds the tree's services even before the RenderView exists.
static PaintCompositingClient* compositingFor(const LocalFrameViewBase& view)
{
    RefPtr document = view.document();
    return document ? paintCompositingClient(*document) : nullptr;
}

// What a RenderView owns on behalf of paint: the image quality controller, created on first use, and the
// view's compositing state (its layer compositor) when the tree has a compositing client. Both used to be
// RenderView members. The compositing state is destroyed first, as the compositor was before.
// Without a compositing client the compositing answers are those of a compositor with accelerated
// compositing off (see PaintCompositingClient.h); only compositor() has none and stops with a capability
// assertion.
class IntegratedRenderViewPaintState final : public RenderViewPaintState, public RefCounted<IntegratedRenderViewPaintState> {
public:
    explicit IntegratedRenderViewPaintState(RenderView& view)
        : m_view(view)
    {
        // Created here, while the view is attached to its tree's services: the compositor must stay
        // reachable while the tree is torn down, when the services can no longer be looked up.
        if (auto* compositing = paintCompositingClient(view))
            m_compositing = compositing->createViewCompositingState(view);
    }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetach() final { }
    bool usesCompositing() const final { return m_compositing && m_compositing->usesCompositing(); }
    void setIsInWindow(bool isInWindow) final
    {
        if (m_compositing)
            m_compositing->setIsInWindow(isInWindow);
    }
    void repaintCompositedLayersIfCompositing() final
    {
        if (m_compositing)
            m_compositing->repaintCompositedLayersIfCompositing();
    }
    bool didRecalcStyleWithNoPendingLayout() final { return m_compositing && m_compositing->didRecalcStyleWithNoPendingLayout(); }
    void updateCompositingLayersAfterLayout() final
    {
        if (m_compositing)
            m_compositing->updateCompositingLayersAfterLayout();
    }
    void scheduleCompositingLayerUpdate() final
    {
        if (m_compositing)
            m_compositing->scheduleCompositingLayerUpdate();
    }
    void willRecalcStyle() final
    {
        if (m_compositing)
            m_compositing->willRecalcStyle();
    }
    void setTracksRepaints(bool tracksRepaints) final
    {
        if (m_compositing)
            m_compositing->setTracksRepaints(tracksRepaints);
    }
    void resetTrackedRepaintRects() final
    {
        if (m_compositing)
            m_compositing->resetTrackedRepaintRects();
    }
    LayerTreeCompositor* layerTreeCompositor() final { return m_compositing ? &m_compositing->layerTreeCompositor() : nullptr; }
    RenderLayerCompositor& compositor() final
    {
        RELEASE_ASSERT_WITH_MESSAGE(m_compositing, "RenderView::compositor() needs a compositing client in the render tree");
        return m_compositing->compositor();
    }
    ImageQualityController& imageQualityController() final
    {
        if (!m_imageQualityController)
            m_imageQualityController = makeUnique<ImageQualityController>(m_view);
        return *m_imageQualityController;
    }

private:
    RenderView& m_view;
    std::unique_ptr<ImageQualityController> m_imageQualityController;
    RefPtr<RenderViewCompositingState> m_compositing;
};

void RenderView::paintImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    // If we ever require layout but receive a paint anyway, something has gone horribly wrong.
    ASSERT(!needsLayout());
    // RenderViews should never be called to paint with an offset not on device pixels.
    ASSERT(LayoutPoint(IntPoint(paintOffset.x(), paintOffset.y())) == paintOffset);

    // This avoids painting garbage between columns if there is a column gap.
    Ref frameView = this->frameView();
    if (frameView->pagination().mode != Pagination::Mode::Unpaginated && paintInfo.shouldPaintWithinRoot(*this))
        paintInfo.context().fillRect(paintInfo.rect, frameView->baseBackgroundColor());

    paintObject(paintInfo, paintOffset);
}


static inline bool rendererObscuresBackground(const RenderElement& rootElement)
{
    auto& style = rootElement.style();
    if (style.usedVisibility() != Visibility::Visible || !style.opacity().isOpaque() || !style.transform().isNone() || !style.offsetPath().isNone())
        return false;

    if (style.border().hasBorderRadius())
        return false;

    if (rootElement.isComposited())
        return false;

    if (rootElement.hasClipPath() && rootElement.isRenderOrLegacyRenderSVGRoot())
        return false;

    auto* rendererForBackground = rootElement.view().rendererForRootBackground();
    if (!rendererForBackground)
        return false;

    if (auto clip = rendererForBackground->style().backgroundLayers().usedFirst().clip(); clip == FillBox::Text || clip == FillBox::BorderAreaText)
        return false;

    return true;
}

void RenderView::paintBoxDecorationsImplementation(PaintInfo& paintInfo, const LayoutPoint&)
{
    if (!paintInfo.shouldPaintWithinRoot(*this))
        return;

    // Check to see if we are enclosed by a layer that requires complex painting rules.  If so, we cannot blit
    // when scrolling, and we need to use slow repaints.  Examples of layers that require this are transparent layers,
    // layers with reflections, or transformed layers.
    // FIXME: This needs to be dynamic.  We should be able to go back to blitting if we ever stop being inside
    // a transform, transparency layer, etc.
    Ref document = this->document();
    for (RefPtr element = document->ownerElement(); element && element->renderer(); element = element->document().ownerElement()) {
        CheckedPtr layer = element->renderer()->enclosingLayer();
        if (layer->cannotBlitToWindow()) {
            frameView().setCannotBlitToWindow();
            break;
        }

        if (CheckedPtr compositingLayer = layer->enclosingCompositingLayerForRepaint().layer) {
            // A composited layer exists only when its tree has a compositing client.
            auto* compositing = paintCompositingClient(*element->renderer());
            if (compositing && !compositing->paintsIntoWindow(*compositingLayer)) {
                frameView().setCannotBlitToWindow();
                break;
            }
        }
    }

    if (!shouldPaintBaseBackground())
        return;

    if (paintInfo.skipRootBackground())
        return;

    bool rootFillsViewport = false;
    bool rootObscuresBackground = false;
    auto shouldPropagateBackgroundPaintingToInitialContainingBlock = true;
    RefPtr documentElement = document->documentElement();
    if (RenderElement* rootRenderer = documentElement ? documentElement->renderer() : nullptr) {
        // The document element's renderer is currently forced to be a block, but may not always be.
        auto* rootBox = dynamicDowncast<RenderBox>(*rootRenderer);
        rootFillsViewport = rootBox && !rootBox->x() && !rootBox->y() && rootBox->borderBoxWidth() >= borderBoxWidth() && rootBox->borderBoxHeight() >= borderBoxHeight();
        rootObscuresBackground = rendererObscuresBackground(*rootRenderer);
        shouldPropagateBackgroundPaintingToInitialContainingBlock = !!rendererForRootBackground();
    }

    if (auto* compositing = paintCompositingClient(*this))
        compositing->rootBackgroundColorOrTransparencyChanged(*this);

    auto& host = frameView().host();
    float pageScaleFactor = host.pageSettings() ? host.pageScaleFactor() : 1;

    // If painting will entirely fill the view, no need to fill the background.
    if (rootFillsViewport && rootObscuresBackground && pageScaleFactor >= 1 && rootElementShouldPaintBaseBackground())
        return;

    // This code typically only executes if the root element's visibility has been set to hidden,
    // if there is a transform on the <html>, or if there is a page scale factor less than 1.
    // Only fill with a background color (typically white) if we're the root document, 
    // since iframes/frames with no background in the child document should show the parent's background.
    // We use the base background color unless the backgroundShouldExtendBeyondPage setting is set,
    // in which case we use the document's background color.
    Ref frameView = this->frameView();
    if (frameView->isTransparent()) // FIXME: This needs to be dynamic. We should be able to go back to blitting if we ever stop being transparent.
        frameView->setCannotBlitToWindow(); // The parent must show behind the child.
    else {
        const Color& documentBackgroundColor = frameView->documentBackgroundColor();
        const Color& backgroundColor = (shouldPropagateBackgroundPaintingToInitialContainingBlock && settings().backgroundShouldExtendBeyondPage() && documentBackgroundColor.isValid()) ? documentBackgroundColor : frameView->baseBackgroundColor();
        if (backgroundColor.isVisible()) {
            CompositeOperator previousOperator = paintInfo.context().compositeOperation();
            paintInfo.context().setCompositeOperation(CompositeOperator::Copy);
            paintInfo.context().fillRect(paintInfo.rect, backgroundColor);
            paintInfo.context().setCompositeOperation(previousOperator);
        } else
            paintInfo.context().clearRect(paintInfo.rect);
    }
}


void LocalFrameViewBase::willPaintContents(GraphicsContext& context, const IntRect&, PaintingState& paintingState, RegionContext* regionContext)
{
    RefPtr document = this->document();

    paintingState.isTopLevelPainter = !MemoryCache::currentPaintTimeStamp();

    if (paintingState.isTopLevelPainter)
        MemoryCache::setCurrentPaintTimeStamp(MonotonicTime::now());

    paintingState.paintBehavior = m_paintBehavior;

    if (RefPtr parentView = (parent() ? host().parentFrameView() : nullptr)) {
        static constexpr OptionSet flagsToCopy {
            PaintBehavior::FlattenCompositingLayers,
            PaintBehavior::Snapshotting,
            PaintBehavior::DefaultAsynchronousImageDecode,
            PaintBehavior::ForceSynchronousImageDecode,
            PaintBehavior::ExcludeReplacedContentExceptForIFrames,
            PaintBehavior::ExcludeText,
            PaintBehavior::FixedAndStickyLayersOnly,
        };
        m_paintBehavior.add(parentView->paintBehavior() & flagsToCopy);
    }

    if (document->printing()) {
        m_paintBehavior.add(PaintBehavior::FlattenCompositingLayers);
        m_paintBehavior.add(PaintBehavior::Snapshotting);
    }

    if (is<AccessibilityRegionContext>(regionContext))
        m_paintBehavior.add(PaintBehavior::FlattenCompositingLayers);

    paintingState.isFlatteningPaintOfRootFrame = (m_paintBehavior & PaintBehavior::FlattenCompositingLayers) && !host().ownerElement() && !context.detectingContentfulPaint();
    host().willPaintContents(paintingState.isFlatteningPaintOfRootFrame);

    ASSERT(!m_isPainting);
    m_isPainting = true;
}

void LocalFrameViewBase::didPaintContents(GraphicsContext& context, const IntRect& dirtyRect, PaintingState& paintingState)
{
    m_isPainting = false;

    host().didPaintContents(paintingState.isFlatteningPaintOfRootFrame, true);

    m_paintBehavior = paintingState.paintBehavior;
    m_lastPaintTime = MonotonicTime::now();

    if (paintingState.isTopLevelPainter)
        MemoryCache::setCurrentPaintTimeStamp(MonotonicTime());

    if (!context.paintingDisabled()) {
        // FIXME: should probably not fire milestones for snapshot painting. https://bugs.webkit.org/show_bug.cgi?id=117623
        host().didPaintContents(false, false);
    }
}

void LocalFrameViewBase::paintContentsImplementation(GraphicsContext& context, const IntRect& dirtyRect, Node* subtreePaintRoot, SecurityOriginPaintPolicy securityOriginPaintPolicy, RegionContext* regionContext)
{
#ifndef NDEBUG
    bool fillWithWarningColor = [&] {
        if (this->document()->printing())
            return false; // Printing, don't fill with warning color (can't remember why).

        if (host().ownerElement())
            return false; // Subframe, don't fill with warning color.

        if (isTransparent())
            return false; // Transparent, don't fill with warning color.

        if (m_paintBehavior.containsAny({ PaintBehavior::SelectionOnly, PaintBehavior::FixedAndStickyLayersOnly }))
            return false; // Don't fill with warning color for selection and fixed-position snapshots.

        if (subtreePaintRoot)
            return false; // Element images are transparent, don't fill with warning color.

        return true;
    }();

    if (fillWithWarningColor) {
        IntRect debugRect = frameRect();
        debugRect.intersect(dirtyRect);
        context.fillRect(debugRect, SRGBA<uint8_t> { 255, 64, 255 });
    }
#endif

    CheckedPtr renderView = this->renderView();
    if (!renderView) {
        LOG_ERROR("called LocalFrameViewBase::paint with nil renderer");
        return;
    }

    if (!layoutContext().inPaintableState())
        return;

    ASSERT(!needsLayout());
    if (needsLayout()) {
        RELEASE_LOG_FORWARDABLE(Layout, LocalFrameViewNotPaintingLayoutNeeded, host().pageID() ? host().pageID()->toUInt64() : 0, host().frameID() ? host().frameID()->toUInt64() : 0, host().isMainFrame());
        return;
    }

    PaintingState paintingState;
    willPaintContents(context, dirtyRect, paintingState, regionContext);

    // subtreePaintRoot is used to draw only one element (and its descendants).
    RenderObject* renderer = subtreePaintRoot ? subtreePaintRoot->renderer() : nullptr;
    CheckedPtr rootLayer = renderView->layer();

    RenderObject::SetLayoutNeededForbiddenScope forbidSetNeedsLayout(rootLayer->renderer());

    rootLayer->paint(context, dirtyRect, LayoutSize(), m_paintBehavior, renderer, { }, securityOriginPaintPolicy == SecurityOriginPaintPolicy::AnyOrigin ? RenderLayer::SecurityOriginPaintPolicy::AnyOrigin : RenderLayer::SecurityOriginPaintPolicy::AccessibleOriginOnly, regionContext);
    if (auto* scrollableRootLayer = rootLayer->scrollableArea()) {
        if (scrollableRootLayer->containsDirtyOverlayScrollbars() && !regionContext)
            scrollableRootLayer->paintOverlayScrollbars(context, dirtyRect, m_paintBehavior, renderer);
    }

    didPaintContents(context, dirtyRect, paintingState);
}


class IntegratedFrameViewPaint final : public FrameViewPaintClient, public RefCounted<IntegratedFrameViewPaint> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    RefPtr<RenderViewPaintState> createViewPaintState(RenderView& view) final
    {
        ++paintCounters().paintStates;
        return adoptRef(*new IntegratedRenderViewPaintState(view));
    }
    void paintView(RenderView& view, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final
    {
        ++paintCounters().viewPaints;
        view.paintImplementation(paintInfo, paintOffset);
    }
    void paintViewBoxDecorations(RenderView& view, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final
    {
        ++paintCounters().viewBoxDecorations;
        view.paintBoxDecorationsImplementation(paintInfo, paintOffset);
    }
    void paintContents(LocalFrameViewBase& view, GraphicsContext& context, const IntRect& dirtyRect, Node* subtreePaintRoot, FrameViewSecurityOriginPaintPolicy policy, RegionContext* regionContext) final
    {
        ++paintCounters().contentPaints;
        view.paintContentsImplementation(context, dirtyRect, subtreePaintRoot, policy == FrameViewSecurityOriginPaintPolicy::AnyOrigin ? LocalFrameViewBase::SecurityOriginPaintPolicy::AnyOrigin : LocalFrameViewBase::SecurityOriginPaintPolicy::AccessibleOriginOnly, regionContext);
    }
    void layoutViewportOriginDidChange(LocalFrameViewBase& view) final
    {
        ++paintCounters().tiledBackingQueries;
        if (auto* compositing = compositingFor(view))
            compositing->layoutViewportOriginDidChange(view);
    }
    bool hasExtendedBackgroundRectForPainting(const LocalFrameViewBase& view) final
    {
        ++paintCounters().tiledBackingQueries;
        auto* compositing = compositingFor(view);
        return compositing && compositing->hasExtendedBackgroundRectForPainting(view);
    }
    IntRect extendedBackgroundRectForPainting(const LocalFrameViewBase& view) final
    {
        ++paintCounters().tiledBackingQueries;
        auto* compositing = compositingFor(view);
        return compositing ? compositing->extendedBackgroundRectForPainting(view) : IntRect();
    }
    // Only the cached handles go (the view keeps its paint state until the renderer dies).
    void willDetachRenderer(RenderObject& renderer) final
    {
        if (auto* view = dynamicDowncast<RenderView>(renderer))
            view->frameView().releaseStageHandles();
    }
};

void installScrollPainter(); // ScrollViewPaint.cpp

void installFrameViewPaintFamily(RenderStageServices& services)
{
    installScrollPainter();
    RELEASE_ASSERT(services.installFamily<FrameViewPaintClient>(adoptRef(*new IntegratedFrameViewPaint), RenderStageKind::Paint) == RenderStageStatus::Ok);
}

} // namespace WebCore
