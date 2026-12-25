/*
 * Copyright (C) 2019 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include "InlineIteratorInlineBox.h"
#include "LayoutElementBox.h"
#include "LayoutIntegrationInlineContent.h"
#include "LayoutIntegrationLineLayoutWork.h"
#include "SVGTextChunk.h"
#include <WebCore/FloatRect.h>
#include <WebCore/InlineIteratorLineBox.h>
#include <WebCore/InlineIteratorTextBox.h>
#include <WebCore/LayoutPoint.h>
#include <WebCore/RenderObjectEnums.h>
#include <wtf/CheckedPtr.h>

namespace WebCore {

class HitTestLocation;
class HitTestRequest;
class HitTestResult;
class IntegratedLineLayoutLayout;
class RenderBlockFlow;
class RenderBox;
class RenderBoxModelObject;
class RenderInline;
struct PaintInfo;

namespace Layout {
class BlockLayoutState;
class InlineDamage;
class InlineLayoutState;
struct InlineLayoutResult;
class LayoutState;
}

namespace LayoutIntegration {

class InlineContent;
struct LineAdjustment;
class LineLayoutState;

DECLARE_ALLOCATOR_WITH_HEAP_IDENTIFIER(LayoutIntegration_LineLayout);

class LineLayout final : public CanMakeCheckedPtr<LineLayout> {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED_WITH_HEAP_IDENTIFIER(LineLayout, LayoutIntegration_LineLayout);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(LineLayout);
public:
    LineLayout(RenderBlockFlow&);
    ~LineLayout();

    static RenderBlockFlow* NODELETE blockContainer(const RenderObject&);
    static LineLayout* containing(RenderObject&);
    static const LineLayout* containing(const RenderObject&);

    static bool NODELETE canUseFor(const RenderBlockFlow&);
    static bool canUseForIntrinsicWidthComputation(const RenderBlockFlow&);
    static bool shouldInvalidateLineLayoutAfterContentChange(const RenderBlockFlow& parent, const RenderObject& rendererWithNewContent, const LineLayout&);
    static bool shouldInvalidateLineLayoutAfterTreeMutation(const RenderBlockFlow& parent, const RenderObject& renderer, const LineLayout&, bool isRemoval);

    void updateFormattingContextGeometries(LayoutUnit availableLogicalWidth);
    void updateOverflow();
    static void updateStyle(const RenderObject&);

    // Partial invalidation.
    bool insertedIntoTree(const RenderElement& parent, RenderObject& child);
    bool removedFromTree(const RenderElement& parent, RenderObject& child);
    bool updateTextContent(const RenderText&, std::optional<size_t> offset, size_t oldLength);
    bool rootStyleWillChange(const RenderBlockFlow&, const Style::ComputedStyle& newStyle);
    bool styleWillChange(const RenderElement&, const Style::ComputedStyle& newStyle, Style::Difference);
    bool boxContentWillChange(const RenderBox&);

    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicWidthConstraints();

    enum class ForceFullLayout : bool { No, Yes };
    std::optional<LayoutRect> layout(RenderBlockFlow::MarginInfo&, ForceFullLayout = ForceFullLayout::No);
    void paint(PaintInfo&, const LayoutPoint& paintOffset, const RenderInline* layerRenderer = nullptr);
    bool hitTest(const HitTestRequest&, HitTestResult&, const HitTestLocation&, const LayoutPoint& accumulatedOffset, HitTestAction, const RenderInline* layerRenderer = nullptr);
    // Moves the margin state of the container past the lines from |begin| to |end| (all that follow, without one), like their layout does.
    // Lines of a block-level box are left out: the box changes the state itself when it is laid out.
    void moveMarginInfoPastLines(RenderBlockFlow::MarginInfo&, size_t begin, std::optional<size_t> end = { }) const;
    void adjustForPagination();
    void shiftLinesByInBlockDirection(LayoutUnit blockShift);

    void collectOverflow();
    LayoutRect inkOverflowBoundingBoxRectFor(const RenderInline&) const;
    Vector<FloatRect> collectInlineBoxRects(const RenderInline&) const;

    LayoutUnit contentLogicalHeight() const;
    std::optional<LayoutUnit> clampedContentLogicalHeight() const;
    bool NODELETE hasEllipsisInBlockDirectionOnLastFormattedLine() const;
    bool contains(const RenderElement& renderer) const;

    bool NODELETE isPaginated() const;
    size_t NODELETE lineCount() const;
    bool hasContent() const { return !!m_inlineContent; }
    bool NODELETE hasContentfulInlineOrBlockLine() const;
    bool NODELETE hasContentfulInlineLine() const;
    bool isSelfCollapsingContent() const;
    bool NODELETE hasInkOverflow() const;
    std::optional<LayoutUnit> firstLineBaseline() const;
    std::optional<LayoutUnit> lastLineBaseline() const;
    LayoutRect firstInlineBoxRect(const RenderInline&) const;
    LayoutRect enclosingBorderBoxRectFor(const RenderInline&) const;

    InlineIterator::TextBoxIterator textBoxesFor(const RenderText&) const;
    InlineIterator::LeafBoxIterator boxFor(const RenderElement&) const;
    InlineIterator::InlineBoxIterator firstInlineBoxFor(const RenderInline&) const;
    InlineIterator::InlineBoxIterator firstRootInlineBox() const;
    InlineIterator::InlineBoxIterator lastRootInlineBox() const;
    InlineIterator::LineBoxIterator firstLineBox() const;
    InlineIterator::LineBoxIterator lastLineBox() const;

    const RenderBlockFlow& flow() const { return downcast<RenderBlockFlow>(*m_rootLayoutBox->rendererForIntegration()); }
    RenderBlockFlow& flow() { return downcast<RenderBlockFlow>(*m_rootLayoutBox->rendererForIntegration()); }

    static void releaseCaches(RenderView&);

#if ENABLE(TREE_DEBUGGING)
    void outputLineTree(WTF::TextStream&, size_t depth) const;
#endif

    // This is temporary, required by partial bailout check.
    bool NODELETE contentNeedsVisualReordering() const;
    bool isDamaged() const { return m_work->isDamaged(); }
    const Layout::InlineDamage* damage() const LIFETIME_BOUND;
#ifndef NDEBUG
    bool hasDetachedContent() const { return m_work->hasDetachedContent(); }
#endif

    FloatRect applySVGTextFragments(SVGTextFragmentMap&&);

    bool NODELETE hasBlocks() const;

private:
    void preparePlacedFloats();
    FloatRect constructContent(const Layout::InlineLayoutState&, std::unique_ptr<Layout::InlineLayoutResult>&&);
    Vector<LineAdjustment> adjustContentForPagination(const Layout::BlockLayoutState&, bool isPartialLayout);
    void updateRenderTreePositions(const Vector<LineAdjustment>&, const Layout::InlineLayoutState&, bool didDiscardContent);

    InlineContent& ensureInlineContent() LIFETIME_BOUND;

    // The layout half reaches its own state through these (LineLayoutLayout.cpp).
    LineLayoutState& state() LIFETIME_BOUND;
    const LineLayoutState& state() const LIFETIME_BOUND;
    Layout::LayoutState& layoutState() LIFETIME_BOUND;
    const Layout::LayoutState& layoutState() const LIFETIME_BOUND;

    Layout::InlineDamage& ensureLineDamage() LIFETIME_BOUND;

    const Layout::ElementBox& rootLayoutBox() const { return *m_rootLayoutBox; }
    Layout::ElementBox& rootLayoutBox() { return *m_rootLayoutBox; }
    void clearInlineContent();
    void releaseCachesAndResetDamage();

    LayoutUnit NODELETE baselineForLine(const InlineDisplay::Line&) const;

    bool NODELETE isContentConsideredStale() const;

    // G5 modern (L3): the bodies of the layout members that tree code also calls, defined in
    // layout/algorithms/g5/modern/LineLayoutLayout.cpp. The public members of the same names forward to
    // them through LineLayoutLayoutClient (rendering/stage/modern/LineLayoutStageClients.h).
    friend class WebCore::IntegratedLineLayoutLayout;
    friend class LineLayoutState;
    void tearDownImplementation();
    bool containsImplementation(const RenderElement& renderer) const;
    LayoutRect enclosingBorderBoxRectForImplementation(const RenderInline&) const;
    static void updateStyleImplementation(const RenderObject&);
    bool rootStyleWillChangeImplementation(const RenderBlockFlow&, const Style::ComputedStyle& newStyle);
    bool styleWillChangeImplementation(const RenderElement&, const Style::ComputedStyle& newStyle, Style::Difference);

private:
    CheckedPtr<Layout::ElementBox> m_rootLayoutBox;
    CheckedPtr<Document> m_document;
    // Never null; set by the constructor, which is layout's.
    const std::unique_ptr<LineLayoutWork> m_work;
    std::unique_ptr<InlineContent> m_inlineContent;
};

#if ENABLE(TREE_DEBUGGING)
// Writes the lines and display boxes of the published line model, for LineLayout::outputLineTree.
void showInlineContent(TextStream&, const InlineContent&, size_t depth, bool isDamaged = false);
#endif

}
}

