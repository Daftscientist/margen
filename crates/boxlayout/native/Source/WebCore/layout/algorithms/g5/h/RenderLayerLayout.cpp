/*
 * Copyright (C) 2006-2024 Apple Inc. All rights reserved.
 * Copyright (C) 2013-2014 Google Inc. All rights reserved.
 * Copyright (C) 2019 Adobe. All rights reserved.
 * Copyright (c) 2020, 2021, 2022, 2026 Igalia S.L.
 *
 * Portions are Copyright (C) 1998 Netscape Communications Corporation.
 *
 * Other contributors:
 *   Robert O'Callahan <roc+@cs.cmu.edu>
 *   David Baron <dbaron@fas.harvard.edu>
 *   Christian Biesinger <cbiesinger@web.de>
 *   Randall Jesup <rjesup@wgate.com>
 *   Roland Mainz <roland.mainz@informatik.med.uni-giessen.de>
 *   Josh Soref <timeless@mac.com>
 *   Boris Zbarsky <bzbarsky@mit.edu>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * Alternatively, the contents of this file may be used under the terms
 * of either the Mozilla Public License Version 1.1, found at
 * http://www.mozilla.org/MPL/ (the "MPL") or the GNU General Public
 * License Version 2.0, found at http://www.fsf.org/copyleft/gpl.html
 * (the "GPL"), in which case the provisions of the MPL or the GPL are
 * applicable instead of those above.  If you wish to allow use of your
 * version of this file only under the terms of one of those two
 * licenses (the MPL or the GPL) and not to allow others to use your
 * version of this file under the LGPL, indicate your decision by
 * deletingthe provisions above and replace them with the notice and
 * other provisions required by the MPL or the GPL, as the case may be.
 * If you do not delete the provisions above, a recipient may use your
 * version of this file under any of the LGPL, the MPL or the GPL.
 */

// RenderLayer's layout half (G5 H): the layer position update that follows layout, style change and
// scrolling. It walks the layer tree in paint order, moves each layer to its renderer's laid-out position,
// recomputes pagination, the ancestor-dependent state (fixed, transformed and sticky ancestors, composited
// scrolling) and the repaint rects, and repaints what moved. These are RenderLayer member definitions
// moved here unchanged from rendering/RenderLayer.cpp, which keeps the layer tree and its stored state. The
// members RenderLayer.cpp forwards are defined here as RenderLayer::<name>Implementation and reached
// through IntegratedRenderLayerLayout (end of file); the ones only this file calls keep their names.

#include "config.h"
#include "RenderLayer.h"

#include "AccessibilityRegionContext.h"
#include "BitmapImage.h"
#include "BorderShape.h"
#include "BoxLayoutShape.h"
#include "CSSFilterRenderer.h"
#include "CSSPropertyNames.h"
#include "ContainerNodeInlines.h"
#include "DebugOverlayRegions.h"
#include "Document.h"
#include "DocumentInteraction.h"
#include "DocumentMarkerController.h"
#include "Element.h"
#include "ElementInlines.h"
#include "FEColorMatrix.h"
#include "FEMerge.h"
#include "FloatConversion.h"
#include "FloatPoint3D.h"
#include "FloatRect.h"
#include "FloatRoundedRect.h"
#include "Gradient.h"
#include "GraphicsContext.h"
#include "GraphicsLayer.h"
#include "HTMLFormControlElement.h"
#include "HTMLFrameOwnerElement.h"
#include "HTMLNames.h"
#include "HitTestRequest.h"
#include "HitTestResult.h"
#include "HitTestingTransformState.h"
#include "ImageDocument.h"
#include "LegacyRenderSVGForeignObject.h"
#include "LegacyRenderSVGImage.h"
#include "LegacyRenderSVGResourceClipper.h"
#include "LegacyRenderSVGRoot.h"
#include "LocalFrameViewBase.h"
#include "Logging.h"
#include "NodeRendererInlines.h"
#include "OverlapTestRequestClient.h"
#include "PlatformMouseEvent.h"
#include "ReferencedSVGResources.h"
#include "RenderAncestorIterator.h"
#include "RenderBoxInlines.h"
#include "RenderDescendantIterator.h"
#include "RenderElementStyleInlines.h"
#include "RenderFlexibleBox.h"
#include "RenderFragmentContainer.h"
#include "RenderFragmentedFlow.h"
#include "RenderImage.h"
#include "RenderInline.h"
#include "RenderIterator.h"
#include "RenderLayerBacking.h"
#include "RenderLayerCompositor.h"
#include "RenderLayerFilters.h"
#include "RenderLayerInlines.h"
#include "RenderLayerModelObjectInlines.h"
#include "RenderLayerSVGAdditionsInlines.h"
#include "RenderLayerScrollableArea.h"
#include "RenderMultiColumnFlow.h"
#include "RenderObjectInlines.h"
#include "RenderReplica.h"
#include "RenderSVGForeignObject.h"
#include "RenderSVGHiddenContainer.h"
#include "RenderSVGInline.h"
#include "RenderSVGModelObject.h"
#include "RenderSVGResourceClipper.h"
#include "RenderSVGResourceContainer.h"
#include "RenderSVGRoot.h"
#include "RenderSVGText.h"
#include "RenderSVGViewportContainer.h"
#include "RenderScrollbar.h"
#include "RenderScrollbarPart.h"
#include "RenderTableCell.h"
#include "RenderTableRow.h"
#include "RenderText.h"
#include "RenderTheme.h"
#include "RenderTreeAsText.h"
#include "RenderTreeMutationDisallowedScope.h"
#include "RenderView.h"
#include "SVGClipPathElement.h"
#include "SVGFilterElement.h"
#include "SVGNames.h"
#include "ScrollAnimator.h"
#include "ScrollSnapOffsetsInfo.h"
#include "Scrollbar.h"
#include "ScrollbarTheme.h"
#include "ScrollbarUpdateScope.h"
#include "ScrollingNodeRegistry.h"
#include "Settings.h"
#include "ShadowRoot.h"
#include "SourceGraphic.h"
#include "StyleAnimationCoordinator.h"
#include "StyleAttributeMutationScope.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StyleProperties.h"
#include "StyleResolver.h"
#include "StyleScaleTransformFunction.h"
#include "StyleTransformResolver.h"
#include "StyleTranslateTransformFunction.h"
#include "Styleable.h"
#include "StyleableRenderAdapter.h"
#include "TransformOperationData.h"
#include "TransformPaintScope.h"
#include "TransformationMatrix.h"
#include "ViewTransition.h"
#include <WebCore/RenderLayerStageClients.h>
#include <ranges>
#include <stdio.h>
#include <wtf/HexNumber.h>
#include <wtf/MonotonicTime.h>
#include <wtf/StdLibExtras.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/CString.h>
#include <wtf/text/MakeString.h>
#include <wtf/text/TextStream.h>

namespace WebCore {

using namespace HTMLNames;

OptionSet<RenderLayer::UpdateLayerPositionsFlag> RenderLayer::flagsForUpdateLayerPositions(RenderLayer& startingLayer)
{
    OptionSet<UpdateLayerPositionsFlag> flags = { CheckForRepaint };

    if (auto* parent = startingLayer.parent()) {
        if (parent->hasFixedContainingBlockAncestor() || (!parent->isRenderViewLayer() && parent->renderer().canContainFixedPositionObjects()))
            flags.add(SeenFixedContainingBlockLayer);

        if (parent->hasTransformedAncestor() || parent->transform())
            flags.add(SeenTransformedLayer);

        if (parent->has3DTransformedAncestor() || (parent->transform() && !parent->transform()->isAffine()))
            flags.add(Seen3DTransformedLayer);

        if (parent->behavesAsFixed() || (parent->renderer().isFixedPositioned() && !parent->hasFixedContainingBlockAncestor()))
            flags.add(SeenFixedLayer);

        if (parent->renderer().isStickilyPositioned())
            flags.add(SeenStickyLayer);

        if (parent->hasCompositedScrollingAncestor() || parent->hasCompositedScrollableOverflow())
            flags.add(SeenCompositedScrollingLayer);
    }

    return flags;
}

void RenderLayer::willUpdateLayerPositions()
{
    if (CheckedPtr markers = renderer().document().markersIfExists())
        markers->invalidateRectsForAllMarkers();
}

#if ENABLE(TREE_DEBUGGING)
static inline bool compositingLogEnabledRenderLayer()
{
    return LogCompositing.state == WTFLogChannelState::On;
}
#endif

void RenderLayer::updateLayerPositionsAfterStyleChangeImplementation(bool environmentChanged)
{
    LOG(Compositing, "RenderLayer %p updateLayerPositionsAfterStyleChange - before", this);
#if ENABLE(TREE_DEBUGGING)
    if (compositingLogEnabledRenderLayer())
        showLayerPositionTree(this);
#endif

    auto updateLayerPositionFlags = [&](bool environmentChanged) {
        auto flags = flagsForUpdateLayerPositions(*this);
        if (environmentChanged)
            flags.add(RenderLayer::EnvironmentChanged);
        return flags;
    };

    if (environmentChanged)
        setSelfAndDescendantsNeedPositionUpdate();

    willUpdateLayerPositions();
    recursiveUpdateLayerPositions(updateLayerPositionFlags(environmentChanged));

    LOG(Compositing, "RenderLayer %p updateLayerPositionsAfterStyleChange - after", this);
#if ENABLE(TREE_DEBUGGING)
    if (compositingLogEnabledRenderLayer())
        showLayerPositionTree(this);
#endif
}

#if ASSERT_ENABLED
uint32_t gUpdatePositionsCount = 0;
uint32_t gVerifyPositionsCount = 0;
uint32_t gVisitedPositionsCount = 0;
#endif

void RenderLayer::updateLayerPositionsAfterLayoutImplementation(bool didFullRepaint, bool environmentChanged)
{
    ASSERT(isRenderViewLayer());

    auto updateLayerPositionFlags = [&](bool didFullRepaint, bool environmentChanged) {
        auto flags = flagsForUpdateLayerPositions(*this);
        if (didFullRepaint) {
            flags.remove(RenderLayer::CheckForRepaint);
            flags.add(RenderLayer::NeedsFullRepaintInBacking);
        }
        if (environmentChanged)
            flags.add(RenderLayer::EnvironmentChanged);
        return flags;
    };

#if ASSERT_ENABLED
    gUpdatePositionsCount = 0;
    gVerifyPositionsCount = 0;
    gVisitedPositionsCount = 0;
#endif

    LOG_WITH_STREAM(Compositing, stream << "RenderLayer " << this << " updateLayerPositionsAfterLayout (environment changed " << environmentChanged << " - before");
#if ENABLE(TREE_DEBUGGING)
    if (compositingLogEnabledRenderLayer())
        showLayerPositionTree(root());
#endif

    if (environmentChanged)
        setSelfAndDescendantsNeedPositionUpdate();

    willUpdateLayerPositions();

    recursiveUpdateLayerPositions(updateLayerPositionFlags(didFullRepaint, environmentChanged));

    LOG(Compositing, "RenderLayer %p updateLayerPositionsAfterLayout - after", this);
#if ASSERT_ENABLED
    LOG_WITH_STREAM(Compositing, stream << "Visited " << gVisitedPositionsCount << ", updated " << gUpdatePositionsCount << " layers, and verified " << gVerifyPositionsCount << " layers");
#endif
#if ENABLE(TREE_DEBUGGING)
    if (compositingLogEnabledRenderLayer())
        showLayerPositionTree(root());
#endif
}

bool RenderLayer::ancestorLayerPositionStateChanged(OptionSet<UpdateLayerPositionsFlag> flags)
{
    return m_hasFixedContainingBlockAncestor != flags.contains(SeenFixedContainingBlockLayer)
        || m_hasTransformedAncestor != flags.contains(SeenTransformedLayer)
        || m_has3DTransformedAncestor != flags.contains(Seen3DTransformedLayer)
        || m_hasFixedAncestor != flags.contains(SeenFixedLayer)
        || m_hasPaginatedAncestor != flags.contains(UpdatePagination)
        || m_hasCompositedScrollingAncestor != flags.contains(SeenCompositedScrollingLayer)
        || m_hasStickyAncestor != flags.contains(SeenStickyLayer);
}

#define LAYER_POSITIONS_ASSERT_ENABLED ASSERT_ENABLED || ENABLE(CONJECTURE_ASSERT)
#if ASSERT_ENABLED
#if ENABLE(TREE_DEBUGGING)
#define LAYER_POSITIONS_ASSERT(assertion, ...) do { \
    if (!(assertion)) [[unlikely]] \
        showLayerPositionTree(root(), this); \
    ASSERT(assertion, __VA_ARGS__); \
} while (0)
#define LAYER_POSITIONS_ASSERT_IMPLIES(condition, assertion) do { \
    if (condition && !(assertion)) [[unlikely]] \
        showLayerPositionTree(root(), this); \
    ASSERT_IMPLIES(condition, assertion); \
} while (0)
#else
#define LAYER_POSITIONS_ASSERT(assertion, ...) ASSERT(assertion, __VA_ARGS__)
#define LAYER_POSITIONS_ASSERT_IMPLIES(condition, assertion) ASSERT_IMPLIES(condition, assertion)
#endif // ENABLE(TREE_DEBUGGING)
#elif ENABLE(CONJECTURE_ASSERT)
#define LAYER_POSITIONS_ASSERT(assertion, ...) CONJECTURE_ASSERT(assertion, __VAR_ARGS__)
#define LAYER_POSITIONS_ASSERT_IMPLIES(condition, assertion) CONJECTURE_ASSERT_IMPLIES(condition, assertion)
#else
#define LAYER_POSITIONS_ASSERT(assertion, ...) ((void)0)
#define LAYER_POSITIONS_ASSERT_IMPLIES(condition, assertion) ((void)0)
#endif

template<RenderLayer::UpdateLayerPositionsMode mode>
void RenderLayer::recursiveUpdateLayerPositions(OptionSet<UpdateLayerPositionsFlag> flags)
{
#if ASSERT_ENABLED
    if (mode == Write)
        gVisitedPositionsCount++;
#endif

    if (ancestorLayerPositionStateChanged(flags))
        flags.add(SubtreeNeedsUpdate);

    if (mode == Write && !needsPositionUpdate() && !flags.containsAny(invalidationLayerPositionsFlags())) {
#if LAYER_POSITIONS_ASSERT_ENABLED
        recursiveUpdateLayerPositions<Verify>(flags);
#endif
        return;
    }

    if (m_layerPositionDirtyBits.contains(LayerPositionUpdates::AllDescendantsNeedPositionUpdate)) {
        LAYER_POSITIONS_ASSERT(mode != Verify);
        flags.add(SubtreeNeedsUpdate);
    }

    if (updateLayerPosition(&flags, mode))
        flags.add(SubtreeNeedsUpdate);

#if ASSERT_ENABLED
    if (mode == Write)
        gUpdatePositionsCount++;
    else
        gVerifyPositionsCount++;
#endif

    if (m_scrollableArea) {
        LAYER_POSITIONS_ASSERT_IMPLIES(mode == Verify, !m_scrollableArea->hasPostLayoutScrollPosition());
        m_scrollableArea->applyPostLayoutScrollPositionIfNeeded();
    }

    // Clear our cached clip rect information.
    if (mode == Write)
        clearClipRects();
    else
        verifyClipRects();

    if (mode == Write && m_scrollableArea && m_scrollableArea->hasOverflowControls()) {
        // FIXME: It looks suspicious to call convertToLayerCoords here
        // as canUseOffsetFromAncestor may be true for an ancestor layer.
        auto offsetFromRoot = offsetFromAncestor(root());
#if LAYER_POSITIONS_ASSERT_ENABLED
        bool changed =
#endif
        m_scrollableArea->positionOverflowControls(roundedIntSize(offsetFromRoot));
        LAYER_POSITIONS_ASSERT_IMPLIES(mode == Verify, !changed);
    }

    if (mode == Write)
        updateLayerListsIfNeeded();
    else {
        LAYER_POSITIONS_ASSERT(!m_visibleDescendantStatusDirty);
        LAYER_POSITIONS_ASSERT(!m_hasSelfPaintingLayerDescendantDirty);
        LAYER_POSITIONS_ASSERT(!m_hasViewportConstrainedDescendantStatusDirty);
        LAYER_POSITIONS_ASSERT(!hasNotIsolatedBlendingDescendantsStatusDirty());
        LAYER_POSITIONS_ASSERT(!m_visibleContentStatusDirty);
    }

    if (flags & UpdatePagination) {
#if LAYER_POSITIONS_ASSERT_ENABLED
        CheckedPtr oldEnclosingPaginationLayer = m_enclosingPaginationLayer.get();
#endif
        updatePagination();
        LAYER_POSITIONS_ASSERT_IMPLIES(mode == Verify, m_enclosingPaginationLayer.get() ==  oldEnclosingPaginationLayer);
    } else if (renderer().isRenderFragmentedFlow()) {
        LAYER_POSITIONS_ASSERT_IMPLIES(mode == Verify, m_enclosingPaginationLayer.get() == this);
        m_enclosingPaginationLayer = *this;
        flags.add(UpdatePagination);
    } else {
        LAYER_POSITIONS_ASSERT_IMPLIES(mode == Verify, !m_enclosingPaginationLayer.get());
        m_enclosingPaginationLayer = nullptr;
    }

    if (m_svgData) {
        if (!is<RenderSVGRoot>(renderer())) {
            ASSERT(!renderer().isFixedPositioned());
            if (mode == Write)
                m_repaintStatus = RepaintStatus::NeedsFullRepaint;
        }

        // Only the outermost <svg> and / <foreignObject> are potentially scrollable.
        // An SVG renderer reused as the document element (e.g. after replaceChild) can
        // scroll via normal block layout, so exclude that case.
        ASSERT_IMPLIES((is<RenderSVGModelObject>(renderer()) || is<RenderSVGText>(renderer()) || is<RenderSVGInline>(renderer())) && !renderer().isDocumentElementRenderer(), !m_scrollableArea);
    }

    auto repaintIfNecessary = [&](bool checkForRepaint) {
        if (mode == Verify) {
            WeakPtr repaintContainer = renderer().containerForRepaint().renderer.get();
            LAYER_POSITIONS_ASSERT(repaintRects() || (isSubtreeVisibilityHiddenOrOpacityZero() || !isSelfPaintingLayer()));
            LAYER_POSITIONS_ASSERT(m_repaintContainer == repaintContainer);
            LAYER_POSITIONS_ASSERT_IMPLIES(repaintRects(), *repaintRects() == renderer().rectsForRepaintingAfterLayout(repaintContainer.get(), RepaintOutlineBounds::Yes));
            return;
        }

        // FIXME: Paint offset cache does not work with RenderLayers as there is not a 1-to-1
        // mapping between them and the RenderObjects. It would be neat to enable
        // LayoutState outside the layout() phase and use it here.
        ASSERT(!renderer().view().frameView().layoutContext().isPaintOffsetCacheEnabled());

        WeakPtr repaintContainer = renderer().containerForRepaint().renderer.get();

        auto oldRects = repaintRects();
        computeRepaintRects(repaintContainer.get());
        auto newRects = repaintRects();

        if (checkForRepaint && shouldRepaintAfterLayout() && newRects) {
            auto needsFullRepaint = repaintStatus() == RepaintStatus::NeedsFullRepaint ? RequiresFullRepaint::Yes : RequiresFullRepaint::No;
            auto resolvedOldRects = valueOrDefault(oldRects);
            renderer().repaintAfterLayoutIfNeeded(WTF::move(repaintContainer), needsFullRepaint, resolvedOldRects, *newRects);
        }
    };

    repaintIfNecessary(flags.contains(CheckForRepaint));

#define UPDATE_OR_VERIFY_STATE_BIT(dest, source) \
    if (mode == Write) \
        dest = source; \
    else \
        LAYER_POSITIONS_ASSERT(dest == source);
    UPDATE_OR_VERIFY_STATE_BIT(this->m_repaintStatus, RepaintStatus::NeedsNormalRepaint);
    UPDATE_OR_VERIFY_STATE_BIT(m_hasFixedContainingBlockAncestor, flags.contains(SeenFixedContainingBlockLayer));
    UPDATE_OR_VERIFY_STATE_BIT(m_hasTransformedAncestor, flags.contains(SeenTransformedLayer));
    UPDATE_OR_VERIFY_STATE_BIT(m_has3DTransformedAncestor, flags.contains(Seen3DTransformedLayer));
    UPDATE_OR_VERIFY_STATE_BIT(m_hasFixedAncestor, flags.contains(SeenFixedLayer));
    UPDATE_OR_VERIFY_STATE_BIT(m_hasStickyAncestor, flags.contains(SeenStickyLayer))
    UPDATE_OR_VERIFY_STATE_BIT(m_hasPaginatedAncestor, flags.contains(UpdatePagination));
    UPDATE_OR_VERIFY_STATE_BIT(m_hasCompositedScrollingAncestor, flags.contains(SeenCompositedScrollingLayer));
#undef UPDATE_OR_VERIFY_STATE_BIT

    // Update the reflection's position and size.
    if (m_reflection) {
        if (mode == Write)
            m_reflection->layout();
        else
            LAYER_POSITIONS_ASSERT(!m_reflection->needsLayout());

    }

    if (!isRenderViewLayer()) {
        if (renderer().canContainFixedPositionObjects())
            flags.add(SeenFixedContainingBlockLayer);

        if (transform()) {
            flags.add(SeenTransformedLayer);
            if (!transform()->isAffine())
                flags.add(Seen3DTransformedLayer);
        }
    }

    // Fixed inside transform behaves like absolute (per spec).
    if (m_hasFixedAncestor || (renderer().isFixedPositioned() && !m_hasFixedContainingBlockAncestor)) {
        LAYER_POSITIONS_ASSERT_IMPLIES(mode == Verify, behavesAsFixed());
        setBehavesAsFixed(true);
        flags.add(SeenFixedLayer);
    }

    if (m_hasStickyAncestor || renderer().isStickilyPositioned())
        flags.add(SeenStickyLayer);

    if (hasCompositedScrollableOverflow())
        flags.add(SeenCompositedScrollingLayer);

    if (flags.containsAny(invalidationLayerPositionsFlags()) || m_layerPositionDirtyBits.contains(LayerPositionUpdates::DescendantNeedsPositionUpdate)) {
        for (RenderLayer* child = firstChild(); child; child = child->nextSibling())
            child->recursiveUpdateLayerPositions<mode>(flags);
    } else {
#if LAYER_POSITIONS_ASSERT_ENABLED
        for (RenderLayer* child = firstChild(); child; child = child->nextSibling())
            child->recursiveUpdateLayerPositions<Verify>(flags);
#endif
    }

    if (renderer().isFixedPositioned() && renderer().settings().acceleratedCompositingForFixedPositionEnabled()) {
        bool intersectsViewport = compositor().fixedLayerIntersectsViewport(*this);
        LAYER_POSITIONS_ASSERT_IMPLIES(mode == Verify, intersectsViewport == m_isFixedIntersectingViewport);
        if (intersectsViewport != m_isFixedIntersectingViewport) {
            m_isFixedIntersectingViewport = intersectsViewport;
            setNeedsPostLayoutCompositingUpdate();
        }
    }

    LAYER_POSITIONS_ASSERT_IMPLIES(mode == Verify, !flags.contains(ContainingClippingLayerChangedSize));
    LAYER_POSITIONS_ASSERT_IMPLIES(mode == Verify, !flags.contains(NeedsFullRepaintInBacking));
    if (mode == Write && isComposited())
        backing()->updateAfterLayout(flags.contains(ContainingClippingLayerChangedSize), flags.contains(NeedsFullRepaintInBacking));

    LAYER_POSITIONS_ASSERT_IMPLIES(mode == Verify, m_layerPositionDirtyBits.isEmpty());
    ASSERT(m_backingProviderLayer == m_backingProviderLayerAtEndOfCompositingUpdate);
    clearLayerPositionDirtyBits();
}

void RenderLayer::updateLayerPositionsAfterOverflowScrollImplementation()
{
    willUpdateLayerPositions();

    // FIXME: why is it OK to not check the ancestors of this layer in order to
    // initialize the HasSeenViewportConstrainedAncestor and HasSeenAncestorWithOverflowClip flags?
    recursiveUpdateLayerPositionsAfterScroll(RenderLayer::IsOverflowScroll);
}

void RenderLayer::updateLayerPositionsAfterDocumentScrollImplementation()
{
    ASSERT(isRenderViewLayer());
    LOG(Scrolling, "RenderLayer::updateLayerPositionsAfterDocumentScroll");

    willUpdateLayerPositions();
    recursiveUpdateLayerPositionsAfterScroll();
}

void RenderLayer::recursiveUpdateLayerPositionsAfterScroll(OptionSet<UpdateLayerPositionsAfterScrollFlag> flags)
{
    // FIXME: This shouldn't be needed, but there are some corner cases where
    // these flags are still dirty. Update so that the check below is valid.
    updateDescendantDependentFlags();

    // If we have no visible content and no visible descendants, there is no point recomputing
    // our rectangles as they will be empty. If our visibility changes, we are expected to
    // recompute all our positions anyway.
    if (!m_hasVisibleDescendant && !m_hasVisibleContent)
        return;

    bool positionChanged = updateLayerPosition();
    if (positionChanged)
        flags.add(HasChangedAncestor);

    if (flags.containsAny({ HasChangedAncestor, HasSeenViewportConstrainedAncestor, IsOverflowScroll }))
        clearClipRects();

    if (renderer().style().hasViewportConstrainedPosition())
        flags.add(HasSeenViewportConstrainedAncestor);

    if (renderer().hasNonVisibleOverflow())
        flags.add(HasSeenAncestorWithOverflowClip);
    
    bool shouldComputeRepaintRects = (flags.contains(HasSeenViewportConstrainedAncestor) || flags.containsAll({ IsOverflowScroll, HasSeenAncestorWithOverflowClip })) && isSelfPaintingLayer();
    // FIXME: We could track the repaint container as we walk down the tree.
    if (shouldComputeRepaintRects)
        computeRepaintRects(renderer().containerForRepaint().renderer.get());

    for (auto* child = firstChild(); child; child = child->nextSibling())
        child->recursiveUpdateLayerPositionsAfterScroll(flags);

    // We don't update our reflection as scrolling is a translation which does not change the size()
    // of an object, thus RenderReplica will still repaint itself properly as the layer position was
    // updated above.
}

void RenderLayer::updatePagination()
{
    m_enclosingPaginationLayer = nullptr;
    
    if (!parent())
        return;
    
    // Each layer that is inside a multicolumn flow thread has to be checked individually and
    // genuinely know if it is going to have to split itself up when painting only its contents (and not any other descendant
    // layers). We track an enclosingPaginationLayer instead of using a simple bit, since we want to be able to get back
    // to that layer easily.
    if (renderer().isRenderFragmentedFlow()) {
        m_enclosingPaginationLayer = *this;
        return;
    }

    if (isNormalFlowOnly()) {
        // Content inside a transform is not considered to be paginated, since we simply
        // paint the transform multiple times in each column, so we don't have to use
        // fragments for the transformed content.
        if (parent()->isTransformed())
            m_enclosingPaginationLayer = nullptr;
        else
            m_enclosingPaginationLayer = parent()->enclosingPaginationLayer(IncludeCompositedPaginatedLayers);
        return;
    }

    // For the new columns code, we want to walk up our containing block chain looking for an enclosing layer. Once
    // we find one, then we just check its pagination status.
    for (const auto* containingBlock = renderer().containingBlock(); containingBlock && !is<RenderView>(*containingBlock); containingBlock = containingBlock->containingBlock()) {
        if (containingBlock->hasLayer()) {
            // Content inside a transform is not considered to be paginated, since we simply
            // paint the transform multiple times in each column, so we don't have to use
            // fragments for the transformed content.
            if (containingBlock->layer()->isTransformed())
                m_enclosingPaginationLayer = nullptr;
            else
                m_enclosingPaginationLayer = containingBlock->layer()->enclosingPaginationLayer(IncludeCompositedPaginatedLayers);
            return;
        }
    }
}

static LayoutRect computeLayerPositionAndIntegralSize(const RenderLayerModelObject& renderer)
{
    if (auto* inlineRenderer = dynamicDowncast<RenderInline>(renderer); inlineRenderer && inlineRenderer->isInline())
        return { LayoutPoint(), inlineRenderer->linesBoundingBox().size() };

    if (auto* boxRenderer = dynamicDowncast<RenderBox>(renderer)) {
        const auto& borderBox = boxRenderer->borderBoxRectInContainer();
        return { boxRenderer->topLeftLocation(), snappedIntSize(borderBox.size(), borderBox.location()) };
    }

    if (auto* svgModelObjectRenderer = dynamicDowncast<RenderSVGModelObject>(renderer)) {
        const auto& frameRect = svgModelObjectRenderer->frameRectEquivalent();
        return { svgModelObjectRenderer->topLeftLocationEquivalent(), enclosingIntRect(frameRect).size() };
    }

    ASSERT_NOT_REACHED();
    return { };
}

bool RenderLayer::updateLayerPosition(OptionSet<UpdateLayerPositionsFlag>* flags, UpdateLayerPositionsMode mode)
{
    auto layerRect = computeLayerPositionAndIntegralSize(renderer());
    auto localPoint = layerRect.location();

    bool geometryChanged = false;
    if (IntSize newSize(layerRect.width().toInt(), layerRect.height().toInt()); newSize != size()) {
        geometryChanged = true;
        setSize(newSize);

#if LAYER_POSITIONS_ASSERT_ENABLED
        LAYER_POSITIONS_ASSERT(mode == Write);
#else
        UNUSED_PARAM(mode);
#endif

        if (flags && renderer().hasNonVisibleOverflow())
            flags->add(ContainingClippingLayerChangedSize);

        // Trigger RenderLayerCompositor::requiresCompositingForFrame() which depends on the contentBoxRect size.
        if (compositor().hasCompositedWidgetContents(renderer()))
            setNeedsPostLayoutCompositingUpdate();
    }

    if (!renderer().isOutOfFlowPositioned()) {
        auto* ancestor = renderer().parent();
        // We must adjust our position by walking up the render tree looking for the
        // nearest enclosing object with a layer.
        while (ancestor && !ancestor->hasLayer()) {
            if (auto* boxRenderer = dynamicDowncast<RenderBox>(ancestor))
                localPoint += boxRenderer->topLeftLocationOffset();
            else if (auto* svgModelObject = dynamicDowncast<RenderSVGModelObject>(ancestor))
                localPoint += svgModelObject->locationOffsetEquivalent();
            ancestor = ancestor->parent();
        }
    }
    
    // Subtract our parent's scroll offset.
#if LAYER_POSITIONS_ASSERT_ENABLED
    std::optional<ScrollingScope> oldBoxScrollingScope = m_boxScrollingScope;
    std::optional<ScrollingScope> oldContentsScrollingScope = m_contentsScrollingScope;
#endif
    RenderLayer* positionedParent;
    if (renderer().isOutOfFlowPositioned() && (positionedParent = enclosingAncestorForPosition(renderer().style().position()))) {
        // For positioned layers, we subtract out the enclosing positioned layer's scroll offset.
        if (positionedParent->renderer().hasNonVisibleOverflow()) {
            if (auto* positionedParentScrollableArea = positionedParent->scrollableArea())
                localPoint -= toLayoutSize(positionedParentScrollableArea->scrollPosition());
        }
        if (positionedParent->renderer().isInFlowPositioned()) {
            if (auto* inlinePositionedParent = dynamicDowncast<RenderInline>(positionedParent->renderer()))
                localPoint += inlinePositionedParent->offsetForInFlowPositionedInline(renderBox());
        }

        ASSERT(positionedParent->contentsScrollingScope());
        m_boxScrollingScope = positionedParent->contentsScrollingScope();
    } else if (auto* parentLayer = parent()) {
        if (parentLayer->renderer().hasNonVisibleOverflow()) {
            if (auto* parentLayerScrollableArea = parentLayer->scrollableArea())
                localPoint -= toLayoutSize(parentLayerScrollableArea->scrollPosition());
        }

        ASSERT(parentLayer->contentsScrollingScope());
        m_boxScrollingScope = parentLayer->contentsScrollingScope();
    }

    if (hasCompositedScrollableOverflow()) {
        if (!m_contentsScrollingScope || m_contentsScrollingScope == m_boxScrollingScope)
            m_contentsScrollingScope = nextScrollingScope();
    } else if (!m_contentsScrollingScope || m_contentsScrollingScope != m_boxScrollingScope)
        m_contentsScrollingScope = m_boxScrollingScope;

    if (renderer().isInFlowPositioned()) {
        if (auto* boxModelObject = dynamicDowncast<RenderBoxModelObject>(renderer())) {
            auto newOffset = boxModelObject->offsetForInFlowPosition();
            geometryChanged |= newOffset != m_offsetForPosition;
            m_offsetForPosition = newOffset;
            localPoint.move(m_offsetForPosition);
        }
    }

    geometryChanged |= location() != localPoint;
    LAYER_POSITIONS_ASSERT_IMPLIES(mode == Verify, !geometryChanged);
    LAYER_POSITIONS_ASSERT_IMPLIES(mode == Verify, oldBoxScrollingScope == m_boxScrollingScope);
    LAYER_POSITIONS_ASSERT_IMPLIES(mode == Verify, oldContentsScrollingScope == m_contentsScrollingScope);
    setLocation(localPoint);
    
    if (geometryChanged && compositor().hasContentCompositingLayers()) {
        if (isComposited())
            setNeedsCompositingGeometryUpdate();
        // This layer's footprint can affect the location of a composited descendant (which may be a sibling in z-order),
        // so trigger a descendant walk from the enclosing stacking context.
        if (auto* sc = stackingContext()) {
            sc->setDescendantsNeedCompositingRequirementsTraversal();
            sc->setDescendantsNeedUpdateBackingAndHierarchyTraversal();
        }
    }

    return geometryChanged;
}

#undef LAYER_POSITIONS_ASSERT_ENABLED
#undef LAYER_POSITIONS_ASSERT
#undef LAYER_POSITIONS_ASSERT_IMPLIES

class IntegratedRenderLayerLayout final : public RenderLayerLayoutClient, public RefCounted<IntegratedRenderLayerLayout> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the layers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    void updateLayerPositionsAfterStyleChange(RenderLayer& layer, bool environmentChanged) final { layer.updateLayerPositionsAfterStyleChangeImplementation(environmentChanged); }
    void updateLayerPositionsAfterLayout(RenderLayer& layer, bool didFullRepaint, bool environmentChanged) final { layer.updateLayerPositionsAfterLayoutImplementation(didFullRepaint, environmentChanged); }
    void updateLayerPositionsAfterOverflowScroll(RenderLayer& layer) final { layer.updateLayerPositionsAfterOverflowScrollImplementation(); }
    void updateLayerPositionsAfterDocumentScroll(RenderLayer& layer) final { layer.updateLayerPositionsAfterDocumentScrollImplementation(); }
};

void installRenderLayerLayoutFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderLayerLayoutClient>(adoptRef(*new IntegratedRenderLayerLayout), RenderStageKind::Layout) == RenderStageStatus::Ok);
}

} // namespace WebCore
