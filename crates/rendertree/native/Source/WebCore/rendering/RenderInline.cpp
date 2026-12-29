/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 * Copyright (C) 2003-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2014 Google Inc. All rights reserved.
 * Copyright (C) 2025 Samuel Weinig <sam@webkit.org>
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
#include "RenderInline.h"

#include "FloatQuad.h"
#include "DocumentEditing.h"
#include "HitTestResult.h"
#include "InlineIteratorBoxInlines.h"
#include "InlineIteratorInlineBox.h"
#include "InlineIteratorLineBox.h"
#include "LayoutIntegrationLineLayout.h"
#include "LegacyInlineTextBox.h"
#include "PositionedLayoutConstraints.h"
#include "RenderBlock.h"
#include "RenderBoxInlines.h"
#include "RenderChildIterator.h"
#include "RenderCounter.h"
#include "RenderElementStyleInlines.h"
#include "RenderElementInlines.h"
#include "RenderFragmentedFlow.h"
#include "RenderGeometryMap.h"
#include "RenderIterator.h"
#include "RenderLayer.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "Settings.h"
#include "TransformState.h"
#include <WebCore/InlineRendererStageClients.h>
#include <WebCore/InlineRendererStageState.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/SetForScope.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

InlineRendererStageBundle::InlineRendererStageBundle(RenderStageServices& services)
    : context(services)
    , layout(services.family<InlineRendererLayoutClient>())
    , paint(services.family<InlineRendererPaintClient>())
{
}

// The typed clients are shared by the renderers of a services context (a few bundles at most, the last
// used one is remembered): a request resolves the renderer's services, then the bundle of those, then
// asks the handle, which yields no client once its service was detached, shut down or replaced.
// Executing a family operation without its service stops explicitly: a required layout or paint
// operation is never replaced by a silent default.
static InlineRendererStageBundle& inlineRendererStageBundle(RenderStageServices& services)
{
    static NeverDestroyed<Vector<std::unique_ptr<InlineRendererStageBundle>>> bundles;
    static InlineRendererStageBundle* last = nullptr;
    if (last && last->context.get() == &services)
        return *last;
    last = nullptr;
    bundles->removeAllMatching([](auto& bundle) { return !bundle->context; });
    for (auto& bundle : bundles.get()) {
        if (bundle->context.get() == &services) {
            last = bundle.get();
            return *last;
        }
    }
    bundles->append(makeUnique<InlineRendererStageBundle>(services));
    last = bundles->last().get();
    return *last;
}

InlineRendererLayoutClient& inlineRendererLayoutClient(const RenderObject& renderer)
{
    auto* services = renderStageServices(renderer);
    auto* client = services ? inlineRendererStageBundle(*services).layout.get() : nullptr;
    RELEASE_ASSERT_WITH_MESSAGE(client, "InlineRenderer layout capability is unavailable");
    return *client;
}

InlineRendererPaintClient& inlineRendererPaintClient(const RenderObject& renderer)
{
    auto* services = renderStageServices(renderer);
    auto* client = services ? inlineRendererStageBundle(*services).paint.get() : nullptr;
    RELEASE_ASSERT_WITH_MESSAGE(client, "InlineRenderer paint capability is unavailable");
    return *client;
}

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderInline);

RenderInline::RenderInline(Type type, Element& element, Style::ComputedStyle&& style)
    : RenderBoxModelObject(type, element, WTF::move(style), TypeFlag::IsRenderInline, { })
{
    setChildrenInline(true);
    ASSERT(isRenderInline());
}

RenderInline::RenderInline(Type type, Document& document, Style::ComputedStyle&& style)
    : RenderBoxModelObject(type, document, WTF::move(style), TypeFlag::IsRenderInline, { })
{
    setChildrenInline(true);
    ASSERT(isRenderInline());
}

RenderInline::~RenderInline() = default;

void RenderInline::willBeDestroyed()
{
    if (!renderTreeBeingDestroyed()) {
        if (auto* inlineBox = firstLegacyInlineBox()) {
            // We can't wait for RenderBoxModelObject::destroy to clear the selection,
            // because by then we will have nuked the line boxes.
            if (isSelectionBorder())
                editing().setNeedsSelectionUpdate(RevealSelectionAfterUpdate::NotForced);

            // If line boxes are contained inside a root, that means we're an inline.
            // In that case, we need to remove all the line boxes so that the parent
            // lines aren't pointing to deleted children. If the first line box does
            // not have a parent that means they are either already disconnected or
            // root lines that can just be destroyed without disconnecting.
            if (inlineBox->parent()) {
                for (auto* box = inlineBox; box; box = box->nextLineBox())
                    box->removeFromParent();
            }
        } else if (auto* parent = this->parent(); parent && parent->isSVGRenderer())
            parent->dirtyLineFromChangedChild();
    }

    m_legacyLineBoxes.deleteLineBoxes();

    RenderBoxModelObject::willBeDestroyed();
}

void RenderInline::updateFromStyle()
{
    RenderBoxModelObject::updateFromStyle();

    // FIXME: Support transforms and reflections on inline flows someday.
    setHasTransformRelatedProperty(false);
    setHasReflection(false);    
}

void RenderInline::styleWillChange(Style::Difference diff, const Style::ComputedStyle& newStyle)
{
    RenderBoxModelObject::styleWillChange(diff, newStyle);

    // RenderInlines forward their absolute positioned descendants to their (non-anonymous) containing block.
    // Check if this non-anonymous containing block can hold the absolute positioned elements when the inline is no longer positioned.
    CheckedPtr container = containingBlock();
    if (!container)
        return;

    const Style::ComputedStyle* oldStyle = hasInitializedStyle() ? &style() : nullptr;
    if (oldStyle)
        removeOutOfFlowBoxesIfNeededOnStyleChange(*container, *oldStyle, newStyle);
}

void RenderInline::styleDidChange(Style::Difference diff, const Style::ComputedStyle* oldStyle)
{
    RenderBoxModelObject::styleDidChange(diff, oldStyle);

    propagateStyleToAnonymousChildren(StylePropagationType::AllChildren);
}

bool RenderInline::mayAffectLayout() const
{
    return inlineRendererLayoutClient(*this).mayAffectLayout(*this);
}

void RenderInline::paint(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    inlineRendererPaintClient(*this).paint(*this, paintInfo, paintOffset);
}

template<typename GeneratorContext>
void RenderInline::generateLineBoxRects(GeneratorContext& context) const
{
    if (auto* lineLayout = LayoutIntegration::LineLayout::containing(*this)) {
        auto inlineBoxRects = lineLayout->collectInlineBoxRects(*this);
        if (inlineBoxRects.isEmpty()) {
            context.addRect({ });
            return;
        }
        for (auto inlineRect : inlineBoxRects)
            context.addRect(inlineRect);
        return;
    }
    if (auto* curr = firstLegacyInlineBox()) {
        for (; curr; curr = curr->nextLineBox())
            context.addRect(FloatRect(curr->topLeft(), curr->size()));
    } else
        context.addRect(FloatRect());
}

class AbsoluteRectsGeneratorContext {
public:
    AbsoluteRectsGeneratorContext(Vector<LayoutRect>& rects, const LayoutPoint& accumulatedOffset)
        : m_rects(rects)
        , m_accumulatedOffset(accumulatedOffset) { }

    void addRect(const FloatRect& rect)
    {
        LayoutRect adjustedRect = LayoutRect(rect);
        adjustedRect.moveBy(m_accumulatedOffset);
        m_rects.append(adjustedRect);
    }
private:
    Vector<LayoutRect>& m_rects;
    const LayoutPoint& m_accumulatedOffset;
};

void RenderInline::boundingRects(Vector<LayoutRect>& rects, const LayoutPoint& accumulatedOffset) const
{
    AbsoluteRectsGeneratorContext context(rects, accumulatedOffset);
    generateLineBoxRects(context);
}

namespace {

class AbsoluteQuadsGeneratorContext {
public:
    AbsoluteQuadsGeneratorContext(const RenderInline* renderer, Vector<FloatQuad>& quads)
        : m_quads(quads)
        , m_geometryMap()
    {
        m_geometryMap.pushMappingsToAncestor(renderer, nullptr);
    }

    void addRect(const FloatRect& rect)
    {
        m_quads.append(m_geometryMap.absoluteRect(rect));
    }
private:
    Vector<FloatQuad>& m_quads;
    RenderGeometryMap m_geometryMap;
};

} // unnamed namespace

void RenderInline::absoluteQuads(Vector<FloatQuad>& quads, bool*) const
{
    AbsoluteQuadsGeneratorContext context(this, quads);
    generateLineBoxRects(context);
}

LayoutUnit RenderInline::offsetLeft() const
{
    return adjustedPositionRelativeToOffsetParent(firstInlineBoxTopLeft()).x();
}

LayoutUnit RenderInline::offsetTop() const
{
    return adjustedPositionRelativeToOffsetParent(firstInlineBoxTopLeft()).y();
}

LayoutPoint RenderInline::firstInlineBoxTopLeft() const
{
    if (auto* lineLayout = LayoutIntegration::LineLayout::containing(*this))
        return lineLayout->firstInlineBoxRect(*this).location();
    if (auto* inlineBox = firstLegacyInlineBox())
        return flooredLayoutPoint(inlineBox->locationIncludingFlipping());
    return { };
}

static LayoutUnit computeMargin(const RenderInline* renderer, const Style::MarginEdge& margin, const Style::ZoomFactor& zoomFactor)
{
    return Style::evaluateMinimum<LayoutUnit>(margin, [&] ALWAYS_INLINE_LAMBDA {
        return std::max<LayoutUnit>(0, renderer->containingBlock()->contentBoxLogicalWidth());
    }, zoomFactor);
}

LayoutUnit RenderInline::marginLeft() const
{
    return computeMargin(this, style().marginLeft(), style().usedZoomForLength());
}

LayoutUnit RenderInline::marginRight() const
{
    return computeMargin(this, style().marginRight(), style().usedZoomForLength());
}

LayoutUnit RenderInline::marginTop() const
{
    return computeMargin(this, style().marginTop(), style().usedZoomForLength());
}

LayoutUnit RenderInline::marginBottom() const
{
    return computeMargin(this, style().marginBottom(), style().usedZoomForLength());
}

LayoutUnit RenderInline::marginStart(const WritingMode writingMode) const
{
    return computeMargin(this, style().marginStart(writingMode), style().usedZoomForLength());
}

LayoutUnit RenderInline::marginEnd(const WritingMode writingMode) const
{
    return computeMargin(this, style().marginEnd(writingMode), style().usedZoomForLength());
}

LayoutUnit RenderInline::marginBefore(const WritingMode writingMode) const
{
    return computeMargin(this, style().marginBefore(writingMode), style().usedZoomForLength());
}

LayoutUnit RenderInline::marginAfter(const WritingMode writingMode) const
{
    return computeMargin(this, style().marginAfter(writingMode), style().usedZoomForLength());
}

ASCIILiteral RenderInline::renderName() const
{
    if (isRelativelyPositioned())
        return "RenderInline (relative positioned)"_s;
    if (isStickilyPositioned())
        return "RenderInline (sticky positioned)"_s;
    // FIXME: Temporary hack while the new generated content system is being implemented.
    if (isPseudoElement())
        return "RenderInline (generated)"_s;
    if (isAnonymous())
        return "RenderInline (generated)"_s;
    return "RenderInline"_s;
}

bool RenderInline::nodeAtPoint(const HitTestRequest& request, HitTestResult& result,
                                const HitTestLocation& locationInContainer, const LayoutPoint& accumulatedOffset, HitTestAction hitTestAction)
{
    ASSERT(layer());
    if (auto* lineLayout = LayoutIntegration::LineLayout::containing(*this))
        return lineLayout->hitTest(request, result, locationInContainer, accumulatedOffset, hitTestAction, this);
    return false;
}

PositionWithAffinity RenderInline::positionForPoint(const LayoutPoint& point, HitTestSource source, const RenderFragmentContainer* fragment)
{
    auto& containingBlock = *this->containingBlock();
    return containingBlock.positionForPoint(point, source, fragment);
}

struct LineEdges {
    float left { 0 };
    float right { 0 };
};

// Lines start on the left or on the right by the direction of the block that lays them out, not by the direction of the inline.
static bool linesStartOnLeft(const RenderInline& renderInline)
{
    CheckedPtr blockContainer = renderInline.containingBlock();
    return (blockContainer ? blockContainer->writingMode() : renderInline.writingMode()).isBidiLTR();
}

// The left and right border edges of the containing block that the inline box makes for absolutely positioned descendants: from the
// start edge on its first line to the end edge on its last line. The end can be on the wrong side of the start, for example when
// the inline is split over two lines and ends further left than it starts.
static std::optional<LineEdges> lineEdgesOfInlineContainingBlock(const RenderInline& renderInline)
{
    auto inlineBox = InlineIterator::lineLeftmostInlineBoxFor(renderInline);
    if (!inlineBox)
        return { };

    // Text in both directions can split the inline into several boxes on one line.
    auto edgesOnLine = [&] {
        auto edges = LineEdges { inlineBox->logicalLeftIgnoringInlineDirection(), inlineBox->logicalRightIgnoringInlineDirection() };
        auto lineIndex = inlineBox->lineIndex();
        for (inlineBox.traverseInlineBoxLineRightward(); inlineBox && inlineBox->lineIndex() == lineIndex; inlineBox.traverseInlineBoxLineRightward()) {
            edges.left = std::min(edges.left, inlineBox->logicalLeftIgnoringInlineDirection());
            edges.right = std::max(edges.right, inlineBox->logicalRightIgnoringInlineDirection());
        }
        return edges;
    };
    auto firstLine = edgesOnLine();
    auto lastLine = firstLine;
    while (inlineBox)
        lastLine = edgesOnLine();

    if (linesStartOnLeft(renderInline))
        return LineEdges { firstLine.left, lastLine.right };
    return LineEdges { lastLine.left, firstLine.right };
}

LayoutUnit RenderInline::innerPaddingBoxWidth() const
{
    auto firstInlineBoxPaddingBoxLeft = LayoutUnit { };
    auto lastInlineBoxPaddingBoxRight = LayoutUnit { };

    if (LayoutIntegration::LineLayout::containing(*this)) {
        auto edges = lineEdgesOfInlineContainingBlock(*this);
        return edges ? std::max(0_lu, LayoutUnit { edges->right } - borderEnd() - LayoutUnit { edges->left } - borderStart()) : 0_lu;
    }

    auto* firstInlineBox = firstLegacyInlineBox();
    auto* lastInlineBox = lastLegacyInlineBox();
    if (!firstInlineBox || !lastInlineBox)
        return { };

    if (writingMode().isBidiLTR()) {
        firstInlineBoxPaddingBoxLeft = firstInlineBox->logicalLeft();
        lastInlineBoxPaddingBoxRight = lastInlineBox->logicalRight();
    } else {
        lastInlineBoxPaddingBoxRight = firstInlineBox->logicalRight();
        firstInlineBoxPaddingBoxLeft = lastInlineBox->logicalLeft();
    }
    return std::max(0_lu, lastInlineBoxPaddingBoxRight - firstInlineBoxPaddingBoxLeft);
}

LayoutUnit RenderInline::innerPaddingBoxHeight() const
{
    auto innerPaddingBoxLogicalHeight = LayoutUnit { isHorizontalWritingMode() ? linesBoundingBox().height() : linesBoundingBox().width() };
    innerPaddingBoxLogicalHeight -= (borderBefore() + borderAfter());
    return innerPaddingBoxLogicalHeight;
}

IntRect RenderInline::linesBoundingBox() const
{
    if (auto* layout = LayoutIntegration::LineLayout::containing(*this)) {
        if (!RenderObject::layoutBox() || !layout->contains(*this)) {
            // Repaint may be issued on subtrees during content mutation with newly inserted renderers
            // (or we just forgot to initiate layout before querying geometry on stale content after moving inline boxes between blocks).
            ASSERT(needsLayout());
            return { };
        }
        if (isRenderSVGInline()) {
            // FIXME: Always build the bounding box like this. LineLayouyt::enclosingBorderBoxRectFor does not include
            // any post-layout box adjustments.
            FloatRect result;
            for (auto box = InlineIterator::lineLeftmostInlineBoxFor(*this); box; box.traverseInlineBoxLineRightward()) {
                auto rect = box->visualRectIgnoringBlockDirection();
                result.unite(rect);
            }
            return enclosingIntRect(result);
        }
        return enclosingIntRect(layout->enclosingBorderBoxRectFor(*this));
    }

    // See <rdar://problem/5289721>, for an unknown reason the linked list here is sometimes inconsistent, first is non-zero and last is zero.  We have been
    // unable to reproduce this at all (and consequently unable to figure ot why this is happening).  The assert will hopefully catch the problem in debug
    // builds and help us someday figure out why.  We also put in a redundant check of lastLineBox() to avoid the crash for now.
    ASSERT(!firstLegacyInlineBox() == !lastLegacyInlineBox());  // Either both are null or both exist.
    IntRect result;
    if (firstLegacyInlineBox() && lastLegacyInlineBox()) {
        // Return the width of the minimal left side and the maximal right side.
        float logicalLeftSide = 0;
        float logicalRightSide = 0;
        for (auto* curr = firstLegacyInlineBox(); curr; curr = curr->nextLineBox()) {
            if (curr == firstLegacyInlineBox() || curr->logicalLeft() < logicalLeftSide)
                logicalLeftSide = curr->logicalLeft();
            if (curr == firstLegacyInlineBox() || curr->logicalRight() > logicalRightSide)
                logicalRightSide = curr->logicalRight();
        }

        bool isHorizontal = writingMode().isHorizontal();

        float x = isHorizontal ? logicalLeftSide : firstLegacyInlineBox()->x();
        float y = isHorizontal ? firstLegacyInlineBox()->y() : logicalLeftSide;
        float width = isHorizontal ? logicalRightSide - logicalLeftSide : lastLegacyInlineBox()->logicalBottom() - x;
        float height = isHorizontal ? lastLegacyInlineBox()->logicalBottom() - y : logicalRightSide - logicalLeftSide;
        result = enclosingIntRect(FloatRect(x, y, width, height));
    }

    return result;
}

LayoutRect RenderInline::linesVisualOverflowBoundingBox() const
{
    if (auto* layout = LayoutIntegration::LineLayout::containing(*this)) {
        if (!RenderObject::layoutBox()) {
            // Repaint may be issued on subtrees during content mutation with newly inserted renderers. 
            ASSERT(needsLayout());
            return { };
        }
        return layout->inkOverflowBoundingBoxRectFor(*this);
    }

    if (!firstLegacyInlineBox() || !lastLegacyInlineBox())
        return { };

    // Return the width of the minimal left side and the maximal right side.
    LayoutUnit logicalLeftSide = LayoutUnit::max();
    LayoutUnit logicalRightSide = LayoutUnit::min();
    for (auto* curr = firstLegacyInlineBox(); curr; curr = curr->nextLineBox()) {
        logicalLeftSide = std::min(logicalLeftSide, curr->logicalLeftVisualOverflow());
        logicalRightSide = std::max(logicalRightSide, curr->logicalRightVisualOverflow());
    }

    const LegacyRootInlineBox& firstRootBox = firstLegacyInlineBox()->root();
    const LegacyRootInlineBox& lastRootBox = lastLegacyInlineBox()->root();

    LayoutUnit logicalTop = firstLegacyInlineBox()->logicalTopVisualOverflow(firstRootBox.lineTop());
    LayoutUnit logicalWidth = logicalRightSide - logicalLeftSide;
    LayoutUnit logicalHeight = lastLegacyInlineBox()->logicalBottomVisualOverflow(lastRootBox.lineBottom()) - logicalTop;

    LayoutRect rect(logicalLeftSide, logicalTop, logicalWidth, logicalHeight);
    if (!writingMode().isHorizontal())
        rect = rect.transposedRect();
    return rect;
}

LayoutRect RenderInline::clippedOverflowRect(const RenderLayerModelObject* repaintContainer, VisibleRectContext context) const
{
    // Only first-letter renderers are allowed in here during layout. They mutate the tree triggering repaints.
#ifndef NDEBUG
    auto insideSelfPaintingInlineBox = [&] {
        if (hasSelfPaintingLayer())
            return true;
        auto* containingBlock = this->containingBlock();
        for (auto* ancestor = this->parent(); ancestor && ancestor != containingBlock; ancestor = ancestor->parent()) {
            if (ancestor->hasSelfPaintingLayer())
                return true;
        }
        return false;
    };
    ASSERT_UNUSED(insideSelfPaintingInlineBox, !view().frameView().layoutContext().isPaintOffsetCacheEnabled() || style().pseudoElementType() == PseudoElementType::FirstLetter || insideSelfPaintingInlineBox());
#endif

    auto knownEmpty = [&] {
        if (firstLegacyInlineBox())
            return false;
        if (LayoutIntegration::LineLayout::containing(*this))
            return false;
        return true;
    };

    if (knownEmpty())
        return LayoutRect();

    auto repaintRect = linesVisualOverflowBoundingBox();
    bool hitRepaintContainer = false;

    // We need to add in the in-flow position offsets of any inlines (including us) up to our
    // containing block.
    RenderBlock* containingBlock = this->containingBlock();
    for (const RenderElement* inlineFlow = this; inlineFlow; inlineFlow = inlineFlow->parent()) {
        auto* renderInline = dynamicDowncast<RenderInline>(*inlineFlow);
        if (!renderInline || inlineFlow == containingBlock)
            break;
        if (inlineFlow == repaintContainer) {
            hitRepaintContainer = true;
            break;
        }
        if (inlineFlow->style().hasInFlowPosition() && inlineFlow->hasLayer())
            repaintRect.move(renderInline->layer()->offsetForInFlowPosition());
    }

    LayoutUnit outlineSize { style().usedOutlineSize(style().usedZoomForLength(), style().deviceScaleFactor()) };
    repaintRect.inflate(outlineSize);

    if (hitRepaintContainer || !containingBlock)
        return repaintRect;

    auto rects = RepaintRects { repaintRect };

    if (containingBlock->hasNonVisibleOverflow())
        containingBlock->applyCachedClipAndScrollPosition(rects, repaintContainer, context);

    rects = containingBlock->computeRects(rects, repaintContainer, context);
    repaintRect = rects.clippedOverflowRect;

    if (outlineSize) {
        for (auto& child : childrenOfType<RenderElement>(*this))
            repaintRect.unite(child.rectWithOutlineForRepaint(repaintContainer, outlineSize));
    }

    return repaintRect;
}

auto RenderInline::rectsForRepaintingAfterLayout(const RenderLayerModelObject* repaintContainer, RepaintOutlineBounds) const -> RepaintRects
{
    // RepaintOutlineBounds is unused for inlines.
    return { clippedOverflowRect(repaintContainer, visibleRectContextForRepaint()) };
}

LayoutRect RenderInline::rectWithOutlineForRepaint(const RenderLayerModelObject* repaintContainer, LayoutUnit outlineWidth) const
{
    LayoutRect r(RenderBoxModelObject::rectWithOutlineForRepaint(repaintContainer, outlineWidth));
    for (auto& child : childrenOfType<RenderElement>(*this))
        r.unite(child.rectWithOutlineForRepaint(repaintContainer, outlineWidth));
    return r;
}

auto RenderInline::computeVisibleRectsUsingPaintOffset(const RepaintRects& rects) const -> RepaintRects
{
    return inlineRendererLayoutClient(*this).computeVisibleRectsUsingPaintOffset(*this, rects);
}

auto RenderInline::computeVisibleRectsInContainer(const RepaintRects& rects, const RenderLayerModelObject* container, VisibleRectContext context) const -> std::optional<RepaintRects>
{
    // Repaint offset cache is only valid for root-relative repainting
    if (view().frameView().layoutContext().isPaintOffsetCacheEnabled() && !container && !context.options.contains(VisibleRectContext::Option::UseEdgeInclusiveIntersection))
        return computeVisibleRectsUsingPaintOffset(rects);

    if (container == this)
        return rects;

    bool containerSkipped;
    RenderElement* localContainer = this->container(container, containerSkipped);
    if (!localContainer)
        return rects;

    auto adjustedRects = rects;
    if (style().hasInFlowPosition() && layer()) {
        // Apply the in-flow position offset when invalidating a rectangle. The layer
        // is translated, but the render box isn't, so we need to do this to get the
        // right dirty rect. Since this is called from RenderObject::setStyle, the relative or sticky position
        // flag on the RenderObject has been cleared, so use the one on the style().
        auto offsetForInFlowPosition = layer()->offsetForInFlowPosition();
        adjustedRects.move(offsetForInFlowPosition);
    }

    if (localContainer->hasNonVisibleOverflow()) {
        // FIXME: Respect the value of context.options.
        SetForScope change(context.options, context.options | VisibleRectContext::Option::ApplyCompositedContainerScrolls);
        bool isEmpty = !downcast<RenderLayerModelObject>(*localContainer).applyCachedClipAndScrollPosition(adjustedRects, container, context);
        if (isEmpty) {
            if (context.options.contains(VisibleRectContext::Option::UseEdgeInclusiveIntersection))
                return std::nullopt;
            return adjustedRects;
        }
    }

    if (containerSkipped) {
        // If the repaintContainer is below o, then we need to map the rect into repaintContainer's coordinates.
        auto containerOffset = container->offsetFromAncestorContainer(*localContainer);
        adjustedRects.move(-containerOffset);
        return adjustedRects;
    }

    return localContainer->computeVisibleRectsInContainer(adjustedRects, container, context);
}

LayoutSize RenderInline::offsetFromContainer(const RenderElement& container, const LayoutPoint&, bool* offsetDependsOnPoint) const
{
    ASSERT(&container == this->container());
    
    LayoutSize offset;    
    if (isInFlowPositioned())
        offset += offsetForInFlowPosition();

    if (auto* box = dynamicDowncast<RenderBox>(container))
        offset -= toLayoutSize(box->scrollPosition());

    if (offsetDependsOnPoint)
        *offsetDependsOnPoint = (is<RenderBox>(container) && container.writingMode().isBlockFlipped()) || is<RenderFragmentedFlow>(container);

    return offset;
}

void RenderInline::mapLocalToContainer(const RenderLayerModelObject* ancestorContainer, TransformState& transformState, OptionSet<MapCoordinatesMode> mode, bool* wasFixed) const
{
    if (ancestorContainer == this)
        return;

    if (view().frameView().layoutContext().isPaintOffsetCacheEnabled() && !ancestorContainer) {
        LayoutSize offset = inlineRendererLayoutClient(*this).cachedPaintOffset(*this);
        if (style().hasInFlowPosition() && layer())
            offset += layer()->offsetForInFlowPosition();
        transformState.move(offset);
        return;
    }

    bool containerSkipped;
    RenderElement* container = this->container(ancestorContainer, containerSkipped);
    if (!container)
        return;

    if (mode.contains(MapCoordinatesMode::ApplyContainerFlip)) {
        if (CheckedPtr box = dynamicDowncast<RenderBox>(*container)) {
            if (container->writingMode().isBlockFlipped()) {
                LayoutPoint centerPoint(transformState.mappedPoint());
                transformState.move(box->flipForWritingMode(centerPoint) - centerPoint);
            }
            mode.remove(MapCoordinatesMode::ApplyContainerFlip);
        }
    }

    LayoutSize containerOffset = offsetFromContainer(*container, LayoutPoint(transformState.mappedPoint()));

    pushOntoTransformState(transformState, mode, ancestorContainer, container, containerOffset, containerSkipped);
    if (containerSkipped)
        return;

    container->mapLocalToContainer(ancestorContainer, transformState, mode, wasFixed);
}

const RenderElement* RenderInline::pushMappingToContainer(const RenderLayerModelObject* ancestorToStopAt, RenderGeometryMap& geometryMap) const
{
    ASSERT(ancestorToStopAt != this);

    bool ancestorSkipped;
    RenderElement* container = this->container(ancestorToStopAt, ancestorSkipped);
    if (!container)
        return nullptr;

    pushOntoGeometryMap(geometryMap, ancestorToStopAt, container, ancestorSkipped);

    return ancestorSkipped ? ancestorToStopAt : container;
}

void RenderInline::updateHitTestResult(HitTestResult& result, const LayoutPoint& point) const
{
    if (result.innerNode())
        return;

    LayoutPoint localPoint(point);
    if (RefPtr node = nodeForHitTest()) {
        result.setInnerNode(node.get());
        if (!result.innerNonSharedNode())
            result.setInnerNonSharedNode(node.get());
        result.setPseudoElementIdentifier(style().pseudoElementIdentifier());
        result.setLocalPoint(localPoint);
    }
}

void RenderInline::deleteLegacyLineBoxes()
{
    m_legacyLineBoxes.deleteLineBoxes();
}

std::unique_ptr<LegacyInlineFlowBox> RenderInline::createInlineFlowBox()
{
    return inlineRendererLayoutClient(*this).createInlineFlowBox(*this);
}

LegacyInlineFlowBox* RenderInline::createAndAppendInlineFlowBox()
{
    return inlineRendererLayoutClient(*this).createAndAppendInlineFlowBox(*this);
}

LayoutUnit lineStartOfInlineContainingBlock(const RenderInline& renderInline)
{
    if (linesStartOnLeft(renderInline) || !LayoutIntegration::LineLayout::containing(renderInline))
        return { };

    auto edges = lineEdgesOfInlineContainingBlock(renderInline);
    if (!edges)
        return { };
    // The containing block starts at the right edge of the first line. When the last line ends to the right of that edge, there is
    // only room for the borders.
    auto left = std::min(LayoutUnit::fromFloatRound(edges->left), LayoutUnit::fromFloatRound(edges->right) - renderInline.borderStart() - renderInline.borderEnd());
    return left - LayoutUnit::fromFloatRound(InlineIterator::lineLeftmostInlineBoxFor(renderInline)->logicalLeftIgnoringInlineDirection());
}

std::optional<LayoutPoint> originOfInlineContainingBlock(const RenderInline& renderInline)
{
    if (auto* inlineBox = renderInline.firstLegacyInlineBox())
        return LayoutPoint { LayoutUnit::fromFloatRound(inlineBox->logicalLeft()), LayoutUnit { inlineBox->logicalTop() } };

    if (!LayoutIntegration::LineLayout::containing(renderInline))
        return LayoutPoint { renderInline.layer()->staticInlinePosition(), renderInline.layer()->staticBlockPosition() };

    if (!renderInline.RenderObject::layoutBox()) {
        // Repaint may be issued on subtrees during content mutation with newly inserted renderers.
        ASSERT(renderInline.needsLayout());
        return { };
    }

    if (auto firstInlineBox = InlineIterator::lineLeftmostInlineBoxFor(renderInline))
        return LayoutPoint { LayoutUnit::fromFloatRound(firstInlineBox->logicalLeftIgnoringInlineDirection()), LayoutUnit { firstInlineBox->logicalTop() } };

    if (auto* blockContainer = renderInline.containingBlock()) {
        // This must be a block with no in-flow content e.g. <div><span><abs pos box></span></div> where we don't construct any display box at all.
        return blockContainer->contentBoxLocation();
    }
    return LayoutPoint { renderInline.layer()->staticInlinePosition(), renderInline.layer()->staticBlockPosition() };
}

LayoutSize RenderInline::offsetForInFlowPositionedInline(const RenderBox* child) const
{
    // FIXME: This function isn't right with mixed writing modes.
    // An inline element is also a containing block without being positioned, with a filter for example.
    if (!canContainAbsolutelyPositionedObjects()) {
        ASSERT_NOT_REACHED();
        return { };
    }

    if (!hasLayer()) {
        // It looks like we are inflow positioned but no layer created yet. It essentially means we don't have an position offset yet.
        return { };
    }

    // When we have an enclosing relpositioned inline, we need to add in the offset of its containing block
    // from the rest of the content, but only in the cases where we know we're positioned
    // relative to the inline itself.
    auto origin = originOfInlineContainingBlock(*this);
    if (!origin)
        return { };

    // Per http://www.w3.org/TR/CSS2/visudet.html#abs-non-replaced-width an absolute positioned box with a static position
    // should locate itself as though it is a normal flow box in relation to its containing block.
    LayoutSize logicalOffset;
    if (!child->style().hasStaticInlinePosition(writingMode().isHorizontal())
        || !child->style().positionArea().isNone() || child->style().justifySelf().isAnchorCenter())
        logicalOffset.setWidth(origin->x());

    if (!child->style().hasStaticBlockPosition(writingMode().isHorizontal())
        || !child->style().positionArea().isNone() || child->style().alignSelf().isAnchorCenter()) {
        // The offset is physical: in a flipped block direction, a box further down the block is further to the left or the top.
        logicalOffset.setHeight(writingMode().isBlockFlipped() ? -origin->y() : origin->y());
    }

    return writingMode().isHorizontal() ? logicalOffset : logicalOffset.transposedSize();
}

void RenderInline::imageChanged(WrappedImagePtr image, const IntRect*)
{
    if (!parent())
        return;

    UNUSED_PARAM(image);

    // FIXME: We can do better.
    repaint();
}

namespace {
    class AbsoluteRectsIgnoringEmptyGeneratorContext : public AbsoluteRectsGeneratorContext {
        public:
            AbsoluteRectsIgnoringEmptyGeneratorContext(Vector<LayoutRect>& rects, const LayoutPoint& accumulatedOffset)
                : AbsoluteRectsGeneratorContext(rects, accumulatedOffset) { }

                void addRect(const FloatRect& rect)
                {
                    if (!rect.isEmpty())
                        AbsoluteRectsGeneratorContext::addRect(rect);
                }
    };
} // unnamed namespace

void RenderInline::collectLineBoxRects(Vector<LayoutRect>& rects, const LayoutPoint& additionalOffset) const
{
    AbsoluteRectsIgnoringEmptyGeneratorContext context(rects, additionalOffset);
    generateLineBoxRects(context);
}

bool isEmptyInline(const RenderInline& renderer)
{
    for (auto& current : childrenOfType<RenderObject>(renderer)) {
        if (current.isFloatingOrOutOfFlowPositioned())
            continue;
        // A counter gets its text after the tree is built. It counts as it will be then.
        if (auto* counter = dynamicDowncast<RenderCounter>(current)) {
            if (!counter->showsNothing())
                return false;
            continue;
        }
        if (auto* text = dynamicDowncast<RenderText>(current)) {
            if (!text->containsOnlyCollapsibleWhitespace())
                return false;
            continue;
        }
        auto* renderInline = dynamicDowncast<RenderInline>(current);
        if (!renderInline || !isEmptyInline(*renderInline))
            return false;
    }
    return true;
}

bool RenderInline::requiresLayer() const
{
    return isInFlowPositioned()
        || createsGroup()
        || hasClipPath()
        || style().willChange().canCreateStackingContext()
        || hasRunningAcceleratedAnimations()
        || requiresRenderingConsolidationForViewTransition();
}

} // namespace WebCore
