/*
 * Copyright (C) 2000 Lars Knoll (knoll@kde.org)
 *           (C) 2000 Antti Koivisto (koivisto@kde.org)
 *           (C) 2000 Dirk Mueller (mueller@kde.org)
 *           (C) 2006 Allan Sandfeld Jensen (kde@carewolf.com)
 *           (C) 2006 Samuel Weinig (sam.weinig@gmail.com)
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

// G5 V (boxlayout stage): the layout-facing half of the view model.
//
// These are the original bodies, moved unchanged out of rendering/RenderView.cpp and
// rendering/LocalFrameViewLayoutContext.cpp: the RenderView layout entry, the initial containing block and
// the layout state a RenderView owns, the layout driver (performLayout with its phases, the debug checks and
// text autosizing) and the detached inline content list. RenderView, LocalFrameViewBase and the layout context
// reach them only through FrameViewLayoutClient.

#include "config.h"
#include <WebCore/FrameViewStageClients.h>

#include "ContainerNodeInlines.h"
#include "Document.h"
#include "DocumentEnums.h"
#include "DocumentHost.h"
#include "DocumentQuirks.h"
#include "FrameViewHost.h"
#include "LayoutBoxGeometry.h"
#include "LayoutDisallowedScope.h"
#include "LayoutInitialContainingBlock.h"
#include "LayoutIntegrationCoverage.h"
#include "LayoutIntegrationFormattingContextLayout.h"
// LayoutIntegrationInlineContent.h destroys Vector<SVGTextFragment> and expects the complete type first.
#include "SVGTextFragment.h"
#include "LayoutIntegrationInlineContent.h"
#include "LayoutIntegrationLineLayout.h"
#include "LayoutState.h"
#include "LocalFrameViewBase.h"
#include "LocalFrameViewLayoutContext.h"
#include "Logging.h"
#include "RenderBlockFlowInlines.h"
#include "RenderBoxInlines.h"
#include "RenderChildIterator.h"
#include "RenderDescendantIterator.h"
#include "RenderElementInlines.h"
#include "RenderLayoutState.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "ScriptDisallowedScope.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleDocumentScope.h"
#include <wtf/RefCounted.h>
#include <wtf/SetForScope.h>
#include <wtf/StackStats.h>
#include <wtf/SystemTracing.h>
#include <wtf/text/TextStream.h>

#if ENABLE(TEXT_AUTOSIZING)
// Text autosizing (not built on this port) is the one part of the layout driver that reads page settings and quirks.
#include "Quirks.h"
#include "Settings.h"
#endif

namespace WebCore {

static FrameViewLayoutCounters& layoutCounters()
{
    static FrameViewLayoutCounters counters;
    return counters;
}
FrameViewLayoutCounters frameViewLayoutCounters() { return layoutCounters(); }

// What a RenderView owns on behalf of boxlayout (the members it used to hold directly, in the same order:
// the layout state is destroyed before the initial containing block it points at).
class IntegratedRenderViewLayoutState final : public RenderViewLayoutState {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(IntegratedRenderViewLayoutState);
public:
    IntegratedRenderViewLayoutState(RenderView& view, Document& document)
        : m_initialContainingBlock(makeUniqueRef<Layout::InitialContainingBlock>(Style::ComputedStyle::clone(view.style())))
        , m_layoutState(makeUniqueRef<Layout::LayoutState>(document.securityOrigin(), LayoutIntegration::layoutQuirksMode(document), LayoutIntegration::boxLayoutSettings(document), m_initialContainingBlock, Layout::LayoutState::Type::Primary, LayoutIntegration::layoutWithFormattingContextForBox, LayoutIntegration::formattingContextRootLogicalWidthForType, LayoutIntegration::formattingContextRootLogicalHeightForType, LayoutIntegration::layoutWithFormattingContextForBlockInInline))
    {
    }
    Layout::InitialContainingBlock& initialContainingBlock() final { return m_initialContainingBlock.get(); }
    Layout::LayoutState& layoutState() final { return m_layoutState.get(); }
    void updateQuirksMode(Document& document) final { m_layoutState->setQuirksMode(LayoutIntegration::layoutQuirksMode(document)); }

private:
    const UniqueRef<Layout::InitialContainingBlock> m_initialContainingBlock;
    const UniqueRef<Layout::LayoutState> m_layoutState;
};

// Detached inline content, kept alive until the next safe point (memory release, end of the rendering
// update, page teardown). The original DetachedInlineContentList, unchanged, behind the abstract store.
class DetachedInlineContentList final : public DetachedInlineContentStore {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(DetachedInlineContentList);
public:
    ~DetachedInlineContentList() final = default;
    void append(std::unique_ptr<LayoutIntegration::InlineContent>&& content) final
    {
        ++layoutCounters().detachedInlineAppends;
        static constexpr unsigned maximumNumberOfDeferredInlineContent = 5000;
        if (m_inlineContent.size() == maximumNumberOfDeferredInlineContent)
            clear();

        m_inlineContent.append(WTF::move(content));
    }
    void clear() final
    {
        m_inlineContent.clear();
    }

private:
    Vector<std::unique_ptr<LayoutIntegration::InlineContent>> m_inlineContent;
};

void RenderView::layoutImplementation()
{
    StackStats::LayoutCheckPoint layoutCheckPoint;
    if (!protect(document())->paginated())
        m_pageLogicalSize = { };

    if (shouldUsePrintingLayout()) {
        if (!m_pageLogicalSize)
            m_pageLogicalSize = LayoutSize(logicalWidth(), 0_lu);
        m_minContentLogicalWidthContribution = m_pageLogicalSize->width();
        m_maxContentLogicalWidthContribution = m_minContentLogicalWidthContribution;
    }

    // Use calcWidth/Height to get the new width/height, since this will take the full page zoom factor into account.
    bool relayoutChildren = !shouldUsePrintingLayout() && (borderBoxWidth() != viewWidth() || borderBoxHeight() != viewHeight());
    if (relayoutChildren) {
        setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);

        for (auto& box : childrenOfType<RenderBox>(*this)) {
            if (box.hasRelativeLogicalHeight()
                || box.style().logicalHeight().isPercentOrCalculated()
                || box.style().logicalMinHeight().isPercentOrCalculated()
                || box.style().logicalMaxHeight().isPercentOrCalculated()
                || box.isRenderOrLegacyRenderSVGRoot()
                )
                box.setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
        }
    }

    ASSERT(!frameView().layoutContext().layoutState());
    if (!needsLayout())
        return;

    LayoutStateMaintainer statePusher(*this, { }, false, valueOrDefault(m_pageLogicalSize).height(), m_pageLogicalHeightChanged);

    m_pageLogicalHeightChanged = false;

    // FIXME: This should be called only when frame view (or the canvas we render onto) size changes.
    updateInitialContainingBlockSize();
    RenderBlockFlow::layout();

#ifndef NDEBUG
    frameView().layoutContext().checkLayoutState();
#endif
}


void RenderView::updateInitialContainingBlockSize()
{
    // Initial containing block has no margin/padding/border.
    m_layoutState->ensureGeometryForBox(*m_initialContainingBlock).setContentBoxSize(frameView().size());
}

#ifndef NDEBUG
class RenderTreeNeedsLayoutChecker {
public :
    RenderTreeNeedsLayoutChecker(const RenderView& renderView)
        : m_renderView(renderView)
    {
    }

    ~RenderTreeNeedsLayoutChecker()
    {
        auto checkAndReportNeedsLayoutError = [] (const RenderObject& renderer) {
            auto needsLayout = [&] {
                if (renderer.needsLayout())
                    return true;
                if (auto* renderBlockFlow = dynamicDowncast<RenderBlockFlow>(renderer); renderBlockFlow && renderBlockFlow->inlineLayout())
                    return renderBlockFlow->inlineLayout()->hasDetachedContent();
                return false;
            };

            if (needsLayout()) {
                WTFReportError(__FILE__, __LINE__, WTF_PRETTY_FUNCTION, "post-layout: dirty renderer(s)");
                renderer.showRenderTreeForThis();
                ASSERT_NOT_REACHED();
            }
        };

        checkAndReportNeedsLayoutError(m_renderView);

        for (auto* descendant = m_renderView.firstChild(); descendant; descendant = descendant->nextInPreOrder(&m_renderView))
            checkAndReportNeedsLayoutError(*descendant);
    }

private:
    const RenderView& m_renderView;
};
#endif


class LayoutFrameScope {
public:
    LayoutFrameScope(LocalFrameViewLayoutContext& layoutContext)
        : m_view(layoutContext.view())
        , m_nestedState(layoutContext.m_layoutNestedState, layoutContext.m_layoutNestedState == LocalFrameViewLayoutContext::LayoutNestedState::NotInLayout ? LocalFrameViewLayoutContext::LayoutNestedState::NotNested : LocalFrameViewLayoutContext::LayoutNestedState::Nested)
        , m_schedulingIsEnabled(layoutContext.m_layoutSchedulingIsEnabled, false)
        , m_previousScrollType(layoutContext.view().currentScrollType())
    {
        m_view->setCurrentScrollType(ScrollType::Programmatic);
    }
        
    ~LayoutFrameScope()
    {
        m_view->setCurrentScrollType(m_previousScrollType);
    }
        
private:
    const Ref<LocalFrameViewBase> m_view;
    SetForScope<LocalFrameViewLayoutContext::LayoutNestedState> m_nestedState;
    SetForScope<bool> m_schedulingIsEnabled;
    ScrollType m_previousScrollType;
};

void LocalFrameViewLayoutContext::performLayoutImplementation(bool canDeferUpdateLayerPositions)
{
    RefPtr host = document()->host();
    RELEASE_ASSERT_WITH_SECURITY_IMPLICATION(!document()->inRenderTreeUpdate());
    ASSERT(LayoutDisallowedScope::isLayoutAllowed());
    ASSERT(!view().isPainting());
    ASSERT(document()->frameView() == &view());
    ASSERT(document());
    ASSERT(document()->backForwardCacheState() == Document::NotInBackForwardCache
        || document()->backForwardCacheState() == Document::AboutToEnterBackForwardCache);
    if (!canPerformLayout()) {
        LOG(Layout, "  is not allowed, bailing");
        return;
    }

    LayoutFrameScope layoutFrameScope(*this);
    TraceScope tracingScope(PerformLayoutStart, PerformLayoutEnd);
    ScriptDisallowedScope::InMainThread scriptDisallowedScope;
    SingleThreadWeakPtr<RenderElement> layoutRoot;
    
    m_layoutTimer.stop();
    m_setNeedsLayoutWasDeferred = false;

#if !LOG_DISABLED
    if (m_firstLayout && !view().host().ownerElement())
        LOG_WITH_STREAM(Layout, stream << "LocalFrameView " << &view() << " elapsed time before first layout: " << document()->timeSinceDocumentCreation());
#endif
#if PLATFORM(IOS_FAMILY)
    if (protect(view())->updateFixedPositionLayoutRect() && subtreeLayoutRoot())
        convertSubtreeLayoutToFullLayout();
#endif
    {
        SetForScope layoutPhase(m_layoutPhase, LayoutPhase::InPreLayout);

        if (!protect(document())->isInStyleInterleavedLayoutForSelfOrAncestor()) {
            // If this is a new top-level layout and there are any remaining tasks from the previous layout, finish them now.
            if (!isLayoutNested() && m_postLayoutTaskTimer.isActive())
                runPostLayoutTasks();

            updateStyleForLayout();
        }

        if (view().hasOneRef())
            return;

        protect(view())->host().autoSizeIfEnabled();
        if (!renderView())
            return;

        layoutRoot = subtreeLayoutRoot() ? subtreeLayoutRoot() : renderView();
        m_needsFullRepaint = is<RenderView>(layoutRoot) && (m_firstLayout || renderView()->printing());

        LOG_WITH_STREAM(Layout, stream << "LocalFrameView " << &view() << " layout " << m_layoutUpdateCount << " - subtree root " << subtreeLayoutRoot() << ", needsFullRepaint " << m_needsFullRepaint);

        protect(view())->host().willDoLayout(layoutRoot);
        m_firstLayout = false;
    }

    Vector<FloatQuad> layoutAreas;
    {
        TraceScope tracingScope(RenderTreeLayoutStart, RenderTreeLayoutEnd);
        SetForScope layoutPhase(m_layoutPhase, LayoutPhase::InRenderTreeLayout);
        ScriptDisallowedScope::InMainThread scriptDisallowedScope;
        SubtreeLayoutStateMaintainer subtreeLayoutStateMaintainer(subtreeLayoutRoot());
        RenderView::RepaintRegionAccumulator repaintRegionAccumulator(renderView());
#ifndef NDEBUG
        RenderTreeNeedsLayoutChecker checker(*renderView());
#endif
        layoutRoot->layout();
#if ENABLE(TEXT_AUTOSIZING)
        {
            CheckedPtr renderView = this->renderView();
            auto state = renderView ? renderView->textAutosizingState() : RenderView::TextAutosizingState::Normal;
            switch (state) {
            case RenderView::TextAutosizingState::Normal:
                applyTextSizingIfNeeded(*layoutRoot.get());
                break;
            case RenderView::TextAutosizingState::ResetScheduled: {
                renderView->resetTextAutosizing();
                // resetTextAutosizing() restores specified font sizes via setStyle. That
                // dirties the render tree only if autosized nodes existed; a dirty tree
                // forces a follow-up layout in this same resize transaction against the
                // still-stale block widths, which must also skip autosize.
                bool resetTriggeredFollowUpLayout = m_frameView->needsLayout();
                renderView->setTextAutosizingState(resetTriggeredFollowUpLayout
                    ? RenderView::TextAutosizingState::SkipAfterReset
                    : RenderView::TextAutosizingState::Normal);
                break;
            }
            case RenderView::TextAutosizingState::SkipAfterReset:
                renderView->setTextAutosizingState(RenderView::TextAutosizingState::Normal);
                break;
            }
        }
#endif
        layoutRoot->absoluteQuads(layoutAreas);

        clearSubtreeLayoutRoot();
        ASSERT(m_percentHeightIgnoreList.isEmptyIgnoringNullReferences());

#if !LOG_DISABLED && ENABLE(TREE_DEBUGGING)
        auto layoutLogEnabled = [] {
            return LogLayout.state == WTFLogChannelState::On;
        };
        if (layoutLogEnabled())
            showRenderTree(renderView());
#endif
    }
    {
        SetForScope layoutPhase(m_layoutPhase, LayoutPhase::InViewSizeAdjust);
        ScriptDisallowedScope::InMainThread scriptDisallowedScope;
        if (is<RenderView>(layoutRoot) && !renderView()->printing()) {
            // This is to protect m_needsFullRepaint's value when layout() is getting re-entered through adjustViewSize().
            SetForScope needsFullRepaint(m_needsFullRepaint);
            protect(view())->host().adjustViewSize();
            // FIXME: Firing media query callbacks synchronously on nested frames could produced a detached FrameView here by
            // navigating away from the current document (see webkit.org/b/173329).
            if (view().hasOneRef())
                return;
        }
    }
    {
        SetForScope layoutPhase(m_layoutPhase, LayoutPhase::InPostLayout);
        if (m_needsFullRepaint)
            renderView()->repaintRootContents();
        ASSERT(!layoutRoot->needsLayout());
        protect(view())->host().didLayout(layoutRoot, canDeferUpdateLayerPositions);
        runOrScheduleAsynchronousTasks(canDeferUpdateLayerPositions);
    }
    view().host().didLayoutRenderTree();
}


#if ENABLE(TEXT_AUTOSIZING)
void LocalFrameViewLayoutContext::applyTextSizingIfNeeded(RenderElement& layoutRoot)
{
    ASSERT(document());
    if (protect(document())->quirks().shouldIgnoreTextAutoSizing())
        return;
    Ref settings = layoutRoot.settings();
    bool idempotentMode = settings->textAutosizingUsesIdempotentMode();
    if (!settings->textAutosizingEnabled() || idempotentMode || renderView()->printing())
        return;
    auto minimumZoomFontSize = settings->minimumZoomFontSize();
    if (!idempotentMode && !minimumZoomFontSize)
        return;
    auto textAutosizingWidth = layoutRoot.page().textAutosizingWidth();
    if (auto overrideWidth = settings->textAutosizingWindowSizeOverrideWidth())
        textAutosizingWidth = overrideWidth;
    if (!idempotentMode && !textAutosizingWidth)
        return;
    layoutRoot.adjustComputedFontSizesOnBlocks(minimumZoomFontSize, textAutosizingWidth);
    if (!layoutRoot.needsLayout())
        return;
    LOG(TextAutosizing, "Text Autosizing: minimumZoomFontSize=%.2f textAutosizingWidth=%.2f", minimumZoomFontSize, textAutosizingWidth);
    layoutRoot.layout();
}
#endif


class IntegratedFrameViewLayout final : public FrameViewLayoutClient, public RefCounted<IntegratedFrameViewLayout> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    std::unique_ptr<RenderViewLayoutState> createViewLayoutState(RenderView& view) final
    {
        ++layoutCounters().viewStates;
        return makeUnique<IntegratedRenderViewLayoutState>(view, view.document());
    }
    void layoutView(RenderView& view) final
    {
        ++layoutCounters().viewLayouts;
        // A view built without a layout service has no initial containing block to lay out against.
        RELEASE_ASSERT_WITH_MESSAGE(view.m_layoutState, "RenderView layout state is unavailable");
        view.layoutImplementation();
    }
    void performLayout(LocalFrameViewLayoutContext& context, bool canDeferUpdateLayerPositions) final
    {
        ++layoutCounters().layoutDrives;
        context.performLayoutImplementation(canDeferUpdateLayerPositions);
    }
    std::unique_ptr<DetachedInlineContentStore> createDetachedInlineContentStore() final
    {
        ++layoutCounters().detachedInlineStores;
        return makeUnique<DetachedInlineContentList>();
    }
    // The view keeps its layout state and handles until the renderer dies; only the cached handles go, so a
    // view that moves to another context never keeps dispatching to the previous one.
    void willDetachRenderer(RenderObject& renderer) final
    {
        if (auto* view = dynamicDowncast<RenderView>(renderer))
            view->frameView().releaseStageHandles();
    }
};

void installFrameViewLayoutFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<FrameViewLayoutClient>(adoptRef(*new IntegratedFrameViewLayout), RenderStageKind::Layout) == RenderStageStatus::Ok);
}

} // namespace WebCore
