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
#include "RenderObject.h"

#include "AXNotificationSink.h"
#include "ControlPart.h"
#if ENABLE(TREE_DEBUGGING)
#include "AXUtilities.h"
#endif
#include "BoundaryPointInlines.h"
#include "ContainerNodeInlines.h"
#include "EditingInlines.h"
#if PLATFORM(IOS_FAMILY)
#include "Editor.h"
#endif
#include "ElementAncestorIteratorInlines.h"
#include "FloatQuad.h"
#include "GeometryUtilities.h"
#include "GraphicsContext.h"
#include "GraphicsLayer.h"
#include "HTMLBRElement.h"
#include "HTMLNames.h"
#include "HitTestResult.h"
#include "LayoutBox.h"
#include "LayoutIntegrationCoverage.h"
#include "LegacyRenderSVGModelObject.h"
#include "LegacyRenderSVGRoot.h"
#include "LocalFrameViewBase.h"
#include "Editing.h"
#include "OutlinePainter.h"
#include "PlatformRenderTheme.h"
#include "PseudoElement.h"
#include "ReferencedSVGResources.h"
#include "RenderChildIterator.h"
#include "RenderCounter.h"
#include "RenderElementInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderFragmentedFlow.h"
#include "RenderGrid.h"
#include "RenderInline.h"
#include "RenderIterator.h"
#include "RenderLayer.h"
#include "RenderLayerBacking.h"
#include "RenderLayerCompositor.h"
#include "RenderLayerScrollableArea.h"
#include "RenderLineBreak.h"
#include "RenderMultiColumnFlow.h"
#include "RenderMultiColumnSet.h"
#include "RenderMultiColumnSpannerPlaceholder.h"
#include "RenderObjectInlines.h"
#include "RenderReplica.h"
#include "RenderSVGBlock.h"
#include "RenderSVGInline.h"
#include "RenderSVGModelObject.h"
#include "RenderStageServices.h"
#include "RenderScrollbarPart.h"
#include "RenderTableRow.h"
#include "RenderTextControl.h"
#include "RenderTextFragment.h"
#include "RenderTheme.h"
#include "RenderTreeBuilder.h"
#include "RenderView.h"
#include "RenderViewTransitionCapture.h"
#include "RenderWidget.h"
#include "RenderedPosition.h"
#include "VisibleUnits.h"
#include "SVGRenderSupport.h"
#include "ScrollAnchoringController.h"
#include "SelectionGeometry.h"
#include "Settings.h"
#include "StyleResolver.h"
#include "StyleTransformResolver.h"
#include "TransformState.h"
#include "ViewTransition.h"
#include <algorithm>
#include <stdio.h>
#include <wtf/HexNumber.h>
#include <wtf/Seconds.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/WeakRandomNumber.h>
#include <wtf/text/TextStream.h>

#include <WebCore/RenderObjectStageState.h>

namespace WebCore {
using namespace HTMLNames;

static inline bool NODELETE canRelyOnAncestorLayerFullRepaint(const RenderObject& rendererToRepaint, const RenderLayer& ancestorLayer)
{
    auto* renderElement = dynamicDowncast<RenderElement>(rendererToRepaint);
    if (!renderElement || !renderElement->hasSelfPaintingLayer())
        return true;
    return ancestorLayer.renderer().hasNonVisibleOverflow();
}

static inline bool fullRepaintIsScheduled(const RenderObject& renderer)
{
    if (!renderer.view().usesCompositing() && !renderer.document().ownerElement())
        return false;
    for (auto* ancestorLayer = renderer.enclosingLayer(); ancestorLayer; ancestorLayer = ancestorLayer->paintOrderParent()) {
        if (ancestorLayer->needsFullRepaint())
            return canRelyOnAncestorLayerFullRepaint(renderer, *ancestorLayer);
    }
    return false;
}

static std::optional<PlatformLayerIdentifier> primaryLayerID(const RenderObject& renderer)
{
    CheckedPtr layerRenderer = dynamicDowncast<RenderLayerModelObject>(renderer);
    if (!layerRenderer)
        return { };

    CheckedPtr layer = layerRenderer->layer();
    if (!layer)
        return { };

    auto* layerBacking = layer->backing();
    if (!layerBacking)
        return { };

    RefPtr graphicsLayer = layerBacking->graphicsLayer();
    if (!graphicsLayer)
        return { };

    return graphicsLayer->primaryLayerID();
}

void RenderObject::absoluteFocusRingQuadsImplementation(Vector<FloatQuad>& quads)
{
    CheckedPtr elementRenderer = dynamicDowncast<RenderElement>(*this);
    if (!elementRenderer)
        return;

    // FIXME: collectFocusRingRects() needs to be passed this transform-unaware
    // localToAbsolute() offset here because OutlinePainter::collectFocusRingRects()
    // implicitly assumes that. This doesn't work correctly with transformed
    // descendants.
    FloatPoint absolutePoint = localToAbsolute();
    auto rects = OutlinePainter::collectFocusRingRects(*elementRenderer, flooredLayoutPoint(absolutePoint), nullptr);
    float deviceScaleFactor = protect(document())->deviceScaleFactor();
    for (auto rect : rects) {
        rect.moveBy(LayoutPoint(-absolutePoint));
        quads.append(localToAbsoluteQuad(FloatQuad(snapRectToDevicePixels(rect, deviceScaleFactor))));
    }
}

RenderObject::RepaintContainerStatus RenderObject::containerForRepaintImplementation() const
{
    CheckedPtr<const RenderLayerModelObject> repaintContainer;
    auto fullRepaintAlreadyScheduled = false;

    auto usesCompositing = view().usesCompositing();
    auto hasRenderersWithPixelMovingFilter = view().hasRenderersWithPixelMovingFilter();
    if (usesCompositing || hasRenderersWithPixelMovingFilter) {
        if (CheckedPtr enclosingLayer = this->enclosingLayer()) {
            if (usesCompositing) {
                auto compLayerStatus = enclosingLayer->enclosingCompositingLayerForRepaint();
                if (compLayerStatus.layer) {
                    repaintContainer = &compLayerStatus.layer->renderer();
                    fullRepaintAlreadyScheduled = compLayerStatus.fullRepaintAlreadyScheduled && canRelyOnAncestorLayerFullRepaint(*this, *compLayerStatus.layer);
                }
            }
            if (hasRenderersWithPixelMovingFilter) {
                if (CheckedPtr pixelMovingFilterLayer = enclosingLayer->enclosingPixelMovingFilterLayer()) {
                    fullRepaintAlreadyScheduled = enclosingLayer->needsFullRepaint() && canRelyOnAncestorLayerFullRepaint(*this, *enclosingLayer);
                    return { fullRepaintAlreadyScheduled, &pixelMovingFilterLayer->renderer() };
                }
            }
        }
    }

    // If we have a flow thread, then we need to do individual repaints within the RenderFragmentContainers instead.
    // Return the flow thread as a repaint container in order to create a chokepoint that allows us to change
    // repainting to do individual region repaints.
    if (CheckedPtr parentRenderFragmentedFlow = enclosingFragmentedFlow()) {
        // If we have already found a repaint container then we will repaint into that container only if it is part of the same
        // flow thread. Otherwise we will need to catch the repaint call and send it to the flow thread.
        CheckedPtr repaintContainerFragmentedFlow = repaintContainer ? repaintContainer->enclosingFragmentedFlow() : nullptr;
        if (!repaintContainerFragmentedFlow || repaintContainerFragmentedFlow != parentRenderFragmentedFlow)
            repaintContainer = WTF::move(parentRenderFragmentedFlow);
    }
    return { fullRepaintAlreadyScheduled, WTF::move(repaintContainer) };
}

void RenderObject::repaintUsingContainerImplementation(SingleThreadWeakPtr<const RenderLayerModelObject>&& repaintContainer, const LayoutRect& r, ClipRepaintToLayer clipRepaintToLayer, RepaintRectIsPartial rectIsPartial) const
{
    if (r.isEmpty())
        return;

    if (!repaintContainer)
        repaintContainer = &view();

    if (CheckedPtr fragmentedFlow = dynamicDowncast<RenderFragmentedFlow>(*repaintContainer)) {
        fragmentedFlow->repaintRectangleInFragments(r);
        return;
    }

    if (!repaintContainer)
        return;

    propagateRepaintToParentWithOutlineAutoIfNeeded(*repaintContainer, r);

    if (repaintContainer->hasFilter() && repaintContainer->layer() && repaintContainer->layer()->requiresFullLayerImageForFilters()) {
        // The full repaint rect of a RenderBox is its visual overflow, which already includes the filter outsets.
        auto useFilterOutsets = RenderLayer::UseFilterOutsets::Add;
        if (rectIsPartial == RepaintRectIsPartial::No && repaintContainer.get() == this && is<RenderBox>(*this))
            useFilterOutsets = RenderLayer::UseFilterOutsets::AlreadyIncluded;
        protect(repaintContainer->layer())->setFilterBackendNeedsRepaintingInRect(r, useFilterOutsets);
        return;
    }

    if (repaintContainer->isRenderView()) {
        CheckedRef view = this->view();
        ASSERT(repaintContainer == view.ptr());
        bool viewHasCompositedLayer = view->isComposited();
        if (!viewHasCompositedLayer || view->layer()->backing()->paintsIntoWindow()) {
            LayoutRect rect = r;
            if (viewHasCompositedLayer && view->layer()->transform())
                rect = LayoutRect(view->layer()->transform()->mapRect(snapRectToDevicePixels(rect, document().deviceScaleFactor())));
            view->repaintViewRectangle(rect);
            return;
        }
    }

    if (view().usesCompositing()) {
        ASSERT(repaintContainer->isComposited());
        if (CheckedPtr layer = repaintContainer->layer())
            layer->setBackingNeedsRepaintInRect(r, clipRepaintToLayer == ClipRepaintToLayer::Yes ? GraphicsLayer::ShouldClipToLayer::Clip : GraphicsLayer::ShouldClipToLayer::DoNotClip);
    }
}

void RenderObject::issueRepaintImplementation(std::optional<LayoutRect> partialRepaintRect, ClipRepaintToLayer clipRepaintToLayer, ForceRepaint forceRepaint, std::optional<LayoutBoxExtent> additionalRepaintOutsets) const
{
    auto repaintContainer = containerForRepaint();
    if (!repaintContainer.renderer)
        repaintContainer = { fullRepaintIsScheduled(*this), &view() };

    if (repaintContainer.fullRepaintIsScheduled && forceRepaint == ForceRepaint::No)
        return;

    LayoutRect repaintRect;

    if (partialRepaintRect) {
        repaintRect = computeRectForRepaint(*partialRepaintRect, repaintContainer.renderer.get());
        if (additionalRepaintOutsets)
            repaintRect.expand(*additionalRepaintOutsets);
    } else
        repaintRect = clippedOverflowRectForRepaint(repaintContainer.renderer.get());

    repaintUsingContainer(repaintContainer.renderer.get(), repaintRect, clipRepaintToLayer, partialRepaintRect ? RepaintRectIsPartial::Yes : RepaintRectIsPartial::No);
}

void RenderObject::repaintImplementation(ForceRepaint forceRepaint) const
{
    if (view().frameView().layoutContext().repaintsBlocked())
        return;

    ASSERT(isDescendantOf(&view()) || is<RenderScrollbarPart>(this) || is<RenderReplica>(this));

    if (view().printing())
        return;
    issueRepaint({ }, ClipRepaintToLayer::No, forceRepaint);
}

void RenderObject::repaintRectangleImplementation(const LayoutRect& repaintRect, ClipRepaintToLayer shouldClipToLayer, ForceRepaint forceRepaint, std::optional<LayoutBoxExtent> additionalRepaintOutsets) const
{
    ASSERT(isDescendantOf(&view()) || is<RenderScrollbarPart>(this) || is<RenderReplica>(this));

    if (view().printing())
        return;
    // FIXME: layoutDelta needs to be applied in parts before/after transforms and
    // repaint containers. https://bugs.webkit.org/show_bug.cgi?id=23308
    auto dirtyRect = repaintRect;
    dirtyRect.move(view().frameView().layoutContext().layoutDelta());
    issueRepaint(dirtyRect, shouldClipToLayer, forceRepaint, additionalRepaintOutsets);
}

void RenderObject::repaintSlowRepaintObjectImplementation() const
{
    ASSERT(isDescendantOf(&view()) || is<RenderScrollbarPart>(this) || is<RenderReplica>(this));

    CheckedRef view = this->view();
    if (view->printing())
        return;

    CheckedPtr repaintContainer = containerForRepaint().renderer;

    auto clipRepaintToLayer = ClipRepaintToLayer::Yes;
    IntRect repaintRect;
    // If this is the root background, we need to check if there is an extended background rect. If
    // there is, then we should not allow painting to clip to the layer size.
    if (isDocumentElementRenderer() || isBody()) {
        clipRepaintToLayer = protect(view->frameView())->hasExtendedBackgroundRectForPainting() ? ClipRepaintToLayer::No : ClipRepaintToLayer::Yes;
        repaintRect = snappedIntRect(view->backgroundRect());
    } else
        repaintRect = snappedIntRect(clippedOverflowRectForRepaint(repaintContainer.get()));

    repaintUsingContainer(repaintContainer.get(), repaintRect, clipRepaintToLayer);
}

void RenderObject::propagateRepaintToParentWithOutlineAutoIfNeeded(const RenderLayerModelObject& repaintContainer, const LayoutRect& repaintRect) const
{
    if (!hasOutlineAutoAncestor())
        return;

    // FIXME: We should really propagate only when the child renderer sticks out.
    bool repaintRectNeedsConverting = false;
    // Issue repaint on the renderer with outline: auto.
    for (CheckedPtr renderer = this; renderer; renderer = renderer->parent()) {
        CheckedPtr originalRenderer = renderer;
        if (CheckedPtr previousMultiColumnSet = dynamicDowncast<RenderMultiColumnSet>(renderer->previousSibling()); previousMultiColumnSet && !renderer->isRenderMultiColumnSet() && !renderer->isLegend()) {
            auto* enclosingMultiColumnFlow = previousMultiColumnSet->multiColumnFlow();
            auto* renderMultiColumnPlaceholder = enclosingMultiColumnFlow->findColumnSpannerPlaceholder(downcast<RenderBox>(*renderer));
            ASSERT(renderMultiColumnPlaceholder);
            renderer = WTF::move(renderMultiColumnPlaceholder);
        }

        bool rendererHasOutlineAutoAncestor = renderer->hasOutlineAutoAncestor() || originalRenderer->hasOutlineAutoAncestor();
        ASSERT(rendererHasOutlineAutoAncestor
            || originalRenderer->outlineStyleForRepaint().outlineStyle() == OutlineStyle::Auto);
        if (originalRenderer == &repaintContainer && rendererHasOutlineAutoAncestor)
            repaintRectNeedsConverting = true;
        if (rendererHasOutlineAutoAncestor)
            continue;
        // Issue repaint on the correct repaint container.
        LayoutRect adjustedRepaintRect = repaintRect;
        CheckedRef outlineStyle = originalRenderer->outlineStyleForRepaint();
        adjustedRepaintRect.inflate(outlineStyle->usedOutlineSize(outlineStyle->usedZoomForLength(), outlineStyle->deviceScaleFactor()));
        if (!repaintRectNeedsConverting)
            repaintContainer.repaintRectangle(adjustedRepaintRect);
        else if (CheckedPtr rendererWithOutline = dynamicDowncast<RenderLayerModelObject>(*originalRenderer)) {
            adjustedRepaintRect = LayoutRect(repaintContainer.localToContainerQuad(FloatRect(adjustedRepaintRect), rendererWithOutline.get()).boundingBox());
            rendererWithOutline->repaintRectangle(adjustedRepaintRect);
        }
        return;
    }
    ASSERT_NOT_REACHED();
}

void RenderObject::capturedInViewTransitionDidChangeImplementation(bool captured)
{
    CheckedPtr<RenderLayer> layerToInvalidate;
    if (isDocumentElementRenderer()) {
        layerToInvalidate = view().layer();
        view().compositor().setRootElementCapturedInViewTransition(captured);
    } else if (hasLayer())
        layerToInvalidate = downcast<RenderLayerModelObject>(*this).layer();

    if (layerToInvalidate) {
        layerToInvalidate->setNeedsPostLayoutCompositingUpdate();
        layerToInvalidate->setNeedsCompositingConfigurationUpdate();

        // Invalidate transform applied by `RenderLayerBacking::updateTransform`.
        layerToInvalidate->setNeedsCompositingGeometryUpdate();
    }

    if (CheckedPtr renderBox = dynamicDowncast<RenderBox>(*this))
        renderBox->invalidateAncestorBackgroundObscurationStatus();

    if (CheckedPtr layerModelRenderer = dynamicDowncast<RenderLayerModelObject>(this)) {
        if (RefPtr activeViewTransition = document().activeViewTransition()) {
            if (CheckedPtr viewTransitionCapture = activeViewTransition->viewTransitionNewPseudoForCapturedElement(*layerModelRenderer)) {
                if (viewTransitionCapture->hasLayer())
                    viewTransitionCapture->layer()->setNeedsCompositingLayerConnection();
            }
        }
    }

}

RenderTheme& RenderObject::theme() const
{
    return RenderTheme::singleton();
}

#if ENABLE(TREE_DEBUGGING)

void printPaintOrderTreeForLiveDocuments()
{
    for (auto& document : Document::allDocuments()) {
        if (!document->renderView())
            continue;
        if (document->host() && document->host()->isRootFrame())
            WTFLogAlways("----------------------root frame--------------------------\n");
        WTFLogAlways("%s", document->url().string().utf8().data());
        showPaintOrderTree(document->renderView());
    }
}

void printRenderTreeForLiveDocuments()
{
    for (auto& document : Document::allDocuments()) {
        if (!document->renderView())
            continue;
        if (document->host() && document->host()->isRootFrame())
            WTFLogAlways("----------------------root frame--------------------------\n");
        WTFLogAlways("%s", document->url().string().utf8().data());
        showRenderTree(document->renderView());
    }
}

void printLayerTreeForLiveDocuments()
{
    for (auto& document : Document::allDocuments()) {
        if (!document->renderView())
            continue;
        if (document->host() && document->host()->isRootFrame())
            WTFLogAlways("----------------------root frame--------------------------\n");
        WTFLogAlways("%s", document->url().string().utf8().data());
        showLayerTree(document->renderView());
    }
}

void printAccessibilityTreeForLiveDocumentsAfterDelay()
{
    // This is useful when debugging pages with frames and site isolation enabled. If all processes
    // dump their tree at once, they will interleave in stderr, making it hard to understand.
    // It's still possible for this to happen with this random delay, but is much less likely.
    auto randomSeconds = Seconds { static_cast<double>(weakRandomNumber<unsigned>() % 21) };
    sleep(randomSeconds);

    printAccessibilityTreeForLiveDocuments();
}

void printAccessibilityTreeForLiveDocuments()
{
    for (auto& document : Document::allDocuments()) {
        if (!document->renderView())
            continue;
        if (document->host()) {
            if (document->host()->isRootFrame())
                WTFLogAlways("\nPID %d: Accessibility tree for root document %p %s", getpid(), document.ptr(), document->url().string().utf8().data());
            else
                WTFLogAlways("\nPID %d: Accessibility tree for non-root document %p %s", getpid(), document.ptr(), document->url().string().utf8().data());
            dumpAccessibilityTreeToStderr(document.get());
        }
    }
}

void printGraphicsLayerTreeForLiveDocuments()
{
    for (auto& document : Document::allDocuments()) {
        if (!document->renderView())
            continue;
        if (document->host() && document->host()->isRootFrame()) {
            WTFLogAlways("Graphics layer tree for root document %p %s", document.ptr(), document->url().string().utf8().data());
            showGraphicsLayerTreeForCompositor(document->renderView()->compositor());
        }
    }
}

#endif // ENABLE(TREE_DEBUGGING)

#if ENABLE(TREE_DEBUGGING)
static void outputRenderTreeLegend(TextStream& stream)
{
    stream.nextLine();
    stream << "(B)lock/(I)nline Box/(A)tomic inline, (A)bsolute/Fi(X)ed/(R)elative/Stic(K)y, (F)loating, (O)verflow clip, Anon(Y)mous/(P)seudo, has(L)ayer, (C)omposited, Content-visibility:(H)idden/(A)uto, (S)kipped content, (M)odern/(L)egacy/Not(-)applicable layout, (+)Needs style recalc, (+)Needs layout";
    stream.nextLine();
}

static const RenderFragmentedFlow* enclosingFragmentedFlowFromRenderer(const RenderObject* renderer)
{
    if (!renderer)
        return nullptr;

    if (renderer->fragmentedFlowState() == RenderObject::FragmentedFlowState::NotInsideFlow)
        return nullptr;

    if (auto* block = dynamicDowncast<RenderBlock>(*renderer))
        return block->cachedEnclosingFragmentedFlow();

    return nullptr;
}

void RenderObject::showLineTreeForThisImplementation() const
{
    auto* blockFlow = dynamicDowncast<RenderBlockFlow>(*this);
    if (!blockFlow)
        return;
    TextStream stream(TextStream::LineMode::MultipleLine, TextStream::Formatting::SVGStyleRect);
    outputRenderTreeLegend(stream);
    outputRenderObject(stream, false, 1);
    blockFlow->outputLineTreeAndMark(stream, nullptr, 2);
    WTFLogAlways("%s", stream.release().utf8().data());
}

void RenderObject::outputRegionsInformationImplementation(TextStream& stream) const
{
    if (CheckedPtr renderFlagmentedFlow = dynamicDowncast<RenderFragmentedFlow>(*this)) {
        auto fragmentContainers = renderFlagmentedFlow->renderFragmentContainerList();

        stream << " [fragment containers ";
        bool first = true;
        for (const auto& fragment : fragmentContainers) {
            if (!first)
                stream << ", ";
            first = false;
            stream << &fragment;
        }
        stream << "]";
    }

    CheckedPtr fragmentedFlow = enclosingFragmentedFlowFromRenderer(this);

    if (!fragmentedFlow) {
        // Only the boxes have region range information.
        // Try to get the flow thread containing block information
        // from the containing block of this box.
        if (is<RenderBox>(*this))
            fragmentedFlow = enclosingFragmentedFlowFromRenderer(protect(containingBlock()).get());
    }

    if (!fragmentedFlow)
        return;

    auto* box = dynamicDowncast<RenderBox>(*this);
    if (!box)
        return;

    RenderFragmentContainer* startContainer = nullptr;
    RenderFragmentContainer* endContainer = nullptr;
    fragmentedFlow->getFragmentRangeForBox(*box, startContainer, endContainer);
    stream << " [spans fragment containers in flow " << fragmentedFlow.get() << " from " << startContainer << " to " << endContainer << "]";
}

void RenderObject::outputRenderObjectImplementation(TextStream& stream, bool mark, int depth) const
{
    if (isNonReplacedAtomicInlineLevelBox())
        stream << "A";
    else if (isInline())
        stream << "I";
    else
        stream << "B";

    if (isPositioned()) {
        if (isRelativelyPositioned())
            stream << "R";
        else if (isStickilyPositioned())
            stream << "K";
        else if (isOutOfFlowPositioned()) {
            if (downcast<RenderElement>(*this).isAbsolutelyPositioned())
                stream << "A";
            else
                stream << "X";
        }
    } else
        stream << "-";

    stream << (isFloating() ? "F" : "-");

    stream << (hasNonVisibleOverflow() ? "O" : "-");

    if (isAnonymous())
        stream << "Y";
    else if (isPseudoElement())
        stream << "P";
    else
        stream << "-";

    stream << (hasLayer() ? "L" : "-");

    stream << (isComposited() ? "C" : "-");

    auto contentVisibility = style().contentVisibility();
    if (contentVisibility == ContentVisibility::Hidden)
        stream << "H";
    else if (contentVisibility == ContentVisibility::Auto)
        stream << "A";
    else
        stream << "-";

    stream << (isSkippedContent() ? "S" : "-");

    if (CheckedPtr renderBlock = dynamicDowncast<RenderBlock>(*this); renderBlock && renderBlock->createsNewFormattingContext()) {
        if (CheckedPtr blockBox = dynamicDowncast<RenderBlockFlow>(*renderBlock))
            stream << (blockBox->childrenInline() && LayoutIntegration::canUseForLineLayout(*blockBox) ? "M" : "L");
        else if (is<RenderFlexibleBox>(*renderBlock))
            stream << "M";
        else
            stream << "L";
    } else
        stream << "-";

    stream << " ";

    stream << (node() && node()->needsStyleRecalc() ? "+" : "-");

    stream << (needsLayout() ? "+" : "-");

    int printedCharacters = 0;
    if (mark) {
        stream << "*";
        ++printedCharacters;
    }

    while (++printedCharacters <= depth * 2)
        stream << " ";

    if (node())
        stream << node()->nodeName().utf8().data() << " ";

    ASCIILiteral name = renderName();
    StringView nameView { name };
    // FIXME: Renderer's name should not include property value listing.
    int pos = nameView.find('(');
    if (pos > 0)
        stream << nameView.left(pos - 1);
    else
        stream << nameView;

    if (style().pseudoElementType())
        stream << " (::" << *style().pseudoElementType() << ")";

    if (auto* renderBox = dynamicDowncast<RenderBox>(*this)) {
        FloatRect boxRect = renderBox->borderBoxRectInContainer();
        if (renderBox->isInFlowPositioned())
            boxRect.move(renderBox->offsetForInFlowPosition());
        stream << " " << boxRect;
    } else if (auto* renderSVGModelObject = dynamicDowncast<RenderSVGModelObject>(*this)) {
        ASSERT(!renderSVGModelObject->isInFlowPositioned());
        stream << " " << renderSVGModelObject->frameRectEquivalent();
    } else if (auto* renderInline = dynamicDowncast<RenderInline>(*this); renderInline && isInFlowPositioned()) {
        FloatSize inlineOffset = renderInline->offsetForInFlowPosition();
        stream << "  (" << inlineOffset.width() << ", " << inlineOffset.height() << ")";
    }

    stream << " renderer (" << this << ")";
    stream << " layout box (" << layoutBox() << ")";

    if (node())
        stream << " node (" << node() << ")";

    if (auto* renderText = dynamicDowncast<RenderText>(*this)) {
        auto value = renderText->text();
        stream << " length->(" << value.length() << ")";

        value = makeStringByReplacingAll(value, '\\', "\\\\"_s);
        value = makeStringByReplacingAll(value, '\n', "\\n"_s);

        const int maxPrintedLength = 80;
        if (value.length() > maxPrintedLength) {
            auto substring = StringView(value).left(maxPrintedLength);
            stream << " \"" << substring.utf8().data() << "\"...";
        } else
            stream << " \"" << value.utf8().data() << "\"";
    }

    if (auto* box = dynamicDowncast<RenderBox>(*this)) {
        if (box->hasRenderOverflow()) {
            auto layoutOverflow = box->layoutOverflowRect();
            stream << " (layout overflow " << layoutOverflow.x() << "," << layoutOverflow.y() << " " << layoutOverflow.width() << "x" << layoutOverflow.height() << ")";

            if (box->hasVisualOverflow()) {
                auto visualOverflow = box->visualOverflowRect();
                stream << " (visual overflow " << visualOverflow.x() << "," << visualOverflow.y() << " " << visualOverflow.width() << "x" << visualOverflow.height() << ")";
            }
        }
    }

    if (auto* renderSVGModelObject = dynamicDowncast<RenderSVGModelObject>(*this)) {
        if (renderSVGModelObject->hasVisualOverflow()) {
            auto visualOverflow = renderSVGModelObject->visualOverflowRectEquivalent();
            stream << " (visual overflow " << visualOverflow.x() << "," << visualOverflow.y() << " " << visualOverflow.width() << "x" << visualOverflow.height() << ")";
        }
    }

    if (auto* multicolSet = dynamicDowncast<RenderMultiColumnSet>(*this))
        stream << " (column count " << multicolSet->computedColumnCount() << ", size " << multicolSet->computedColumnWidth() << "x" << multicolSet->computedColumnHeight() << ", gap " << multicolSet->columnGap() << ")";

    outputRegionsInformation(stream);

    if (needsLayout()) {
        stream << " layout->";
        if (selfNeedsLayout())
            stream << "[self]";
        if (normalChildNeedsLayout())
            stream << "[normal child]";
        if (outOfFlowChildNeedsLayout())
            stream << "[out-of-flow child]";
        if (needsSimplifiedNormalFlowLayout())
            stream << "[simplified]";
        if (needsOutOfFlowMovementLayout())
            stream << "[out-of-flow movement]";
        if (outOfFlowChildNeedsStaticPositionLayout())
            stream << "[out of flow child needs parent layout]";
    }

    if (RefPtr element = dynamicDowncast<Element>(node()))
        stream << element->attributesForDescription();

    stream.nextLine();
}

void RenderObject::outputRenderSubTreeAndMarkImplementation(TextStream& stream, const RenderObject* markedObject, int depth) const
{
    outputRenderObject(stream, markedObject == this, depth);

    if (auto* blockFlow = dynamicDowncast<RenderBlockFlow>(*this)) {
        blockFlow->outputFloatingObjects(stream, depth + 1);
        blockFlow->outputLineTreeAndMark(stream, nullptr, depth + 1);
    }

    for (CheckedPtr child = firstChildSlow(); child; child = child->nextSibling())
        child->outputRenderSubTreeAndMark(stream, markedObject, depth + 1);
}

#endif

} // namespace WebCore

namespace WebCore {
static void makeBidiSelectionVisuallyContiguousIfNeeded(const SelectionEndpointDirections directions, const SimpleRange& range, Vector<SelectionGeometry>& geometries)
{
#if !PLATFORM(IOS_FAMILY)
    UNUSED_PARAM(directions);
    UNUSED_PARAM(range);
    UNUSED_PARAM(geometries);
#else
    if (!protect(range.startContainer().document())->editor().shouldDrawVisuallyContiguousBidiSelection())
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

class IntegratedRenderObjectPaint final : public RenderObjectPaintClient, public RefCounted<IntegratedRenderObjectPaint> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    void makeBidiSelectionVisuallyContiguousIfNeeded(SelectionEndpointDirections d, const SimpleRange& r, Vector<SelectionGeometry>& g) final { WebCore::makeBidiSelectionVisuallyContiguousIfNeeded(d, r, g); }
    void willDetachRenderer(RenderObject& r) final
    {
        r.m_stageState->paint.reset();
        if (r.hasRareData())
            r.ensureRareData().controlPart.clear();
    }
    void absoluteFocusRingQuads(RenderObject& r, Vector<FloatQuad>& q) final { r.absoluteFocusRingQuadsImplementation(q); }
    RenderObject::RepaintContainerStatus containerForRepaint(const RenderObject& r) final { return r.containerForRepaintImplementation(); }
    void repaintUsingContainer(const RenderObject& r, SingleThreadWeakPtr<const RenderLayerModelObject>&& c, const LayoutRect& rect, RenderObject::ClipRepaintToLayer clip, RenderObject::RepaintRectIsPartial partial) final { r.repaintUsingContainerImplementation(WTF::move(c), rect, clip, partial); }
    void issueRepaint(const RenderObject& r, std::optional<LayoutRect> rect, RenderObject::ClipRepaintToLayer clip, RenderObject::ForceRepaint force, std::optional<LayoutBoxExtent> outsets) final { r.issueRepaintImplementation(rect, clip, force, outsets); }
    void repaint(const RenderObject& r, RenderObject::ForceRepaint force) final { r.repaintImplementation(force); }
    void repaintRectangle(const RenderObject& r, const LayoutRect& rect, RenderObject::ClipRepaintToLayer clip, RenderObject::ForceRepaint force, std::optional<LayoutBoxExtent> outsets) final { r.repaintRectangleImplementation(rect, clip, force, outsets); }
    void repaintSlowRepaintObject(const RenderObject& r) final { r.repaintSlowRepaintObjectImplementation(); }
    void capturedInViewTransitionDidChange(RenderObject& r, bool captured) final { r.capturedInViewTransitionDidChangeImplementation(captured); }
    std::optional<PlatformLayerIdentifier> primaryLayerID(const RenderObject& r) final { return WebCore::primaryLayerID(r); }
#if ENABLE(TREE_DEBUGGING)
    void showLineTree(const RenderObject& r) final { r.showLineTreeForThisImplementation(); }
    void outputRenderObject(const RenderObject& r, TextStream& s, bool mark, int depth) final { r.outputRenderObjectImplementation(s, mark, depth); }
    void outputRenderSubTreeAndMark(const RenderObject& r, TextStream& s, const RenderObject* mark, int depth) final { r.outputRenderSubTreeAndMarkImplementation(s, mark, depth); }
    void outputRegionsInformation(const RenderObject& r, TextStream& s) final { r.outputRegionsInformationImplementation(s); }
#endif
};
void installRenderObjectPaintFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderObjectPaintClient>(adoptRef(*new IntegratedRenderObjectPaint), RenderStageKind::Paint) == RenderStageStatus::Ok);
}
} // namespace WebCore

namespace WebCore {
Vector<FloatRect> RenderObject::absoluteBorderAndTextRects(const SimpleRange& range, OptionSet<BoundingRectBehavior> behavior)
{
    protect(range.start.document())->updateLayoutIgnorePendingStylesheets();
    return absoluteBorderAndTextRectsFromPublishedGeometry(range, behavior);
}

Vector<FloatRect> RenderObject::clientBorderAndTextRects(const SimpleRange& range)
{
    protect(range.start.document())->updateLayoutIgnorePendingStylesheets();
    return clientBorderAndTextRectsFromPublishedGeometry(range);
}

} // namespace WebCore

namespace WebCore {
class ConcreteRenderObjectControlAttachment final : public RenderObjectControlAttachment, public RefCounted<ConcreteRenderObjectControlAttachment> {
public:
    explicit ConcreteRenderObjectControlAttachment(RefPtr<ControlPart>&& part) : m_part(WTF::move(part)) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    ControlPart* part() const { return m_part.get(); }
private:
    RefPtr<ControlPart> m_part;
};
ControlPart* RenderObjectControlPart::get() const
{
    auto* attachment = static_cast<ConcreteRenderObjectControlAttachment*>(m_attachment.get());
    return attachment ? attachment->part() : nullptr;
}
RenderObjectControlPart& RenderObjectControlPart::operator=(RefPtr<ControlPart>&& part)
{
    if (part)
        m_attachment = adoptRef(*new ConcreteRenderObjectControlAttachment(WTF::move(part)));
    else
        m_attachment = nullptr;
    return *this;
}
} // namespace WebCore
