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

// LineLayout's tree half (G5 modern, L3): what is read from the lines of a block after a layout. It
// finds the lines a renderer is in, hands out the line and box iterators, and answers line counts,
// content heights, baselines, the rectangles of inline boxes and hit tests, all from the published
// line model (LayoutIntegration::InlineContent). Building and laying out the lines moved unchanged to
// layout/algorithms/g5/modern/LineLayoutLayout.cpp, and painting is in
// paint/g5/modern/LayoutIntegrationLineLayoutPaint.cpp. The eight layout members that tree code also
// calls are forwarders at the end of this file (rendering/stage/modern/LineLayoutStageClients.h).

#include "config.h"
#include "LayoutIntegrationLineLayout.h"

#include "FontCascadeInlines.h"
#include "HitTestLocation.h"
#include "HitTestRequest.h"
#include "HitTestResult.h"
#include "InlineDamage.h"
#include "InlineDisplayBoxInlines.h"
#include "RenderBlockFlow.h"
#include "RenderBlockFlowInlines.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderInline.h"
#include "RenderObjectInlines.h"
#include "Settings.h"
#include <WebCore/LayoutIntegrationLayerPaintScope.h>
#include <WebCore/LineLayoutStageClients.h>
#include <WebCore/LineLayoutStageState.h>
#include <ranges>
#include <wtf/Assertions.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/text/TextStream.h>

namespace WebCore {
namespace LayoutIntegration {

DEFINE_ALLOCATOR_WITH_HEAP_IDENTIFIER(LayoutIntegration_LineLayout);

static const InlineDisplay::Line& lastLineWithInflowContent(const InlineDisplay::Lines& lines)
{
    // Out-of-flow/float content only don't produce lines with inline content. They should not be taken into
    // account when computing content box height/baselines.
    for (auto& line : lines | std::views::reverse) {
        ASSERT(line.boxCount());
        if (line.hasContentfulInFlowBox())
            return line;
    }
    return lines.first();
}

static inline bool NODELETE isContentRenderer(const RenderObject& renderer)
{
    // FIXME: These fake renderers have their parent set but are not actually in the tree.
    return !renderer.isRenderReplica() && !renderer.isRenderScrollbarPart();
}

RenderBlockFlow* LineLayout::blockContainer(const RenderObject& renderer)
{
    if (!isContentRenderer(renderer))
        return nullptr;

    for (auto* parent = renderer.parent(); parent; parent = parent->parent()) {
        if (!parent->childrenInline())
            return nullptr;
        if (auto* renderBlockFlow = dynamicDowncast<RenderBlockFlow>(*parent))
            return renderBlockFlow;
    }

    return nullptr;
}

LineLayout* LineLayout::containing(RenderObject& renderer)
{
    if (!isContentRenderer(renderer))
        return { };

    if (!renderer.isInline()) {
        // IFC may contain block level boxes (floats and out-of-flow boxes).
        if (renderer.isRenderSVGBlock()) {
            // SVG content inside svg root shows up as block (see RenderSVGBlock). We only support inline root svg as "atomic content".
            return { };
        }
        if (renderer.isRenderFrameSet()) {
            // Since RenderFrameSet is not a RenderBlock, finding container for nested framesets can't use containingBlock ancestor walk.
            if (CheckedPtr parent = dynamicDowncast<RenderBlockFlow>(renderer.parent()))
                return parent->inlineLayout();
            return { };
        }
        auto adjustedContainingBlock = [&]() -> RenderBlockFlow* {
            if (renderer.isOutOfFlowPositioned()) {
                // Here we are looking for the containing block as if the out-of-flow box was inflow (for static position purpose).
                CheckedPtr containingBlock = renderer.parent();
                if (is<RenderInline>(containingBlock))
                    containingBlock = containingBlock->containingBlock();
                return dynamicDowncast<RenderBlockFlow>(containingBlock.unsafeGet());
            }
            if (renderer.isFloating()) {
                // Note that containigBlock() on boxes in top layer (i.e. dialog) may return incorrect result during style change even with not-yet-updated style.
                return dynamicDowncast<RenderBlockFlow>(RenderObject::containingBlockForPositionType(downcast<RenderBox>(renderer).style().position(), renderer));
            }
            if (CheckedPtr parentInlineBox = dynamicDowncast<RenderInline>(renderer.parent())) {
                return dynamicDowncast<RenderBlockFlow>(parentInlineBox->containingBlock());
            }
            if (auto* parentBlock = dynamicDowncast<RenderBlockFlow>(renderer.parent())) {
                if (parentBlock->childrenInline()) {
                    // The same setting LayoutIntegration::boxLayoutSettings reports, read where it is stored: the
                    // tree half does not ask layout code for it.
                    ASSERT(parentBlock->document().settings().anonymousBlockGenerationDisabled());
                    return parentBlock;
                }
            }
            return { };
        };
        if (CheckedPtr blockContainer = adjustedContainingBlock())
            return blockContainer->inlineLayout();
        return { };
    }

    if (CheckedPtr container = blockContainer(renderer))
        return container->inlineLayout();

    return { };
}

const LineLayout* LineLayout::containing(const RenderObject& renderer)
{
    return containing(const_cast<RenderObject&>(renderer));
}

bool LineLayout::isPaginated() const
{
    return m_inlineContent && m_inlineContent->isPaginated();
}

bool LineLayout::hasEllipsisInBlockDirectionOnLastFormattedLine() const
{
    if (!m_inlineContent)
        return false;

    auto& displayContent = m_inlineContent->displayContent();
    for (size_t lineIndex = displayContent.lines.size(); lineIndex--;) {
        auto& line = displayContent.lines[lineIndex];
        if (!line.hasContentfulInFlowBox()) {
            // Out-of-flow content could initiate a line with no inline content.
            continue;
        }
        if (!line.hasEllipsis())
            return false;
        auto lastFormattedLineEllipsis = displayContent.lineEllipsis(lineIndex);
        return lastFormattedLineEllipsis->type == InlineDisplay::Line::Ellipsis::Type::Block;
    }
    return false;
}

std::optional<LayoutUnit> LineLayout::clampedContentLogicalHeight() const
{
    if (!m_inlineContent)
        return { };

    auto& lines = m_inlineContent->displayContent().lines;
    if (lines.isEmpty()) {
        // Out-of-flow only content (and/or with floats) may produce blank inline content.
        return { };
    }

    auto firstTruncatedLineIndex = [&]() -> std::optional<size_t> {
        for (size_t lineIndex = 0; lineIndex < lines.size(); ++lineIndex) {
            if (lines[lineIndex].isFullyTruncatedInBlockDirection())
                return lineIndex;
        }
        return { };
    }();
    if (!firstTruncatedLineIndex)
        return { };
    if (!*firstTruncatedLineIndex) {
        // This content is fully truncated in the block direction.
        return LayoutUnit { };
    }

    auto contentHeight = lines[*firstTruncatedLineIndex - 1].lineBoxLogicalRect().maxY() - lines.first().lineBoxLogicalRect().y();
    auto offsetAndGaps = m_inlineContent->firstLinePaginationOffset() + m_inlineContent->clearBeforeAfterGaps();
    return LayoutUnit { contentHeight + offsetAndGaps };
}

LayoutUnit LineLayout::contentLogicalHeight() const
{
    if (!m_inlineContent)
        return { };

    auto& lines = m_inlineContent->displayContent().lines;
    if (lines.isEmpty()) {
        // Out-of-flow only content (and/or with floats) may produce blank inline content.
        return { };
    }

    auto contentHeight = lastLineWithInflowContent(lines).lineBoxLogicalRect().maxY() - lines.first().lineBoxLogicalRect().y();
    auto offsetAndGaps = m_inlineContent->firstLinePaginationOffset() + m_inlineContent->clearBeforeAfterGaps();
    return LayoutUnit { contentHeight + offsetAndGaps };
}

bool LineLayout::isSelfCollapsingContent() const
{
    if (!m_inlineContent || !m_inlineContent->hasContentfulInFlowBox())
        return true;

    auto& displayContent = m_inlineContent->displayContent();
    for (auto& line : displayContent.lines) {
        if (line.hasContentfulInlineLevelBox())
            return false;
        if (line.hasBlockLevelBox()) {
            auto blockLevelBox = [&]() -> RenderBox* {
                for (auto index = line.firstBoxIndex(); index < line.lastBoxIndex(); ++index) {
                    if (displayContent.boxes[index].isBlockLevelBox())
                        return dynamicDowncast<RenderBox>(displayContent.boxes[index].layoutBox().rendererForIntegration());
                    ASSERT(displayContent.boxes[index].isInlineBox());
                }
                return { };
            };
            if (CheckedPtr renderBox = blockLevelBox(); renderBox && !renderBox->isSelfCollapsingBlock())
                return false;
        }
    }
    return true;
}

bool LineLayout::hasContentfulInlineOrBlockLine() const
{
    return m_inlineContent && m_inlineContent->hasContentfulInFlowBox();
}

bool LineLayout::hasContentfulInlineLine() const
{
    return m_inlineContent && m_inlineContent->hasContentfulInlineLevelBox();
}

size_t LineLayout::lineCount() const
{
    if (!m_inlineContent)
        return 0;
    if (!m_inlineContent->hasContentfulInFlowBox())
        return 0;

    auto& lines = m_inlineContent->displayContent().lines;
    if (lines.isEmpty())
        return 0;
    // In some cases (trailing out-of-flow, non-contentful content after <br>) we produce last line with no content but root inline box only.
    return lines.last().hasContentfulInFlowBox() ? lines.size() : lines.size() - 1;
}

bool LineLayout::hasInkOverflow() const
{
    return m_inlineContent && m_inlineContent->hasInkOverflow();
}

static float baselineForEmptyContent(const RenderBlockFlow& rootRenderer)
{
    CheckedPtr rootLayoutBox = rootRenderer.layoutBox();
    if (!rootLayoutBox) {
        ASSERT_NOT_REACHED();
        return { };
    }

    auto& fontMetrics = rootRenderer.style().metricsOfPrimaryFont();
    auto ascent = fontMetrics.ascent();
    auto descent = fontMetrics.descent();
    auto baseline = ascent + (rootLayoutBox->firstLineStyle().computedLineHeight() - (ascent + descent)) / 2;
    return rootRenderer.borderAndPaddingBefore() + baseline;
}

std::optional<LayoutUnit> LineLayout::firstLineBaseline() const
{
    if (!m_inlineContent) {
        // FIXME: We should really ASSERT here but table code asks for baseline even before running layout.
        // and we get here by having a LineLayout object initiated by preferred with computation.
        return { };
    }

    auto baselineForLineOrBlock = [&](auto& line) -> std::optional<LayoutUnit> {
        if (!line.hasContentfulInFlowBox())
            return { };

        if (auto* blockLevelBox = m_inlineContent->blockLevelBoxForLine(line)) {
            // For block-in-inline look for the baseline of the child box.
            CheckedRef blockRenderer = downcast<RenderBox>(*blockLevelBox->layoutBox().rendererForIntegration());
            return blockRenderer->firstLineBaseline();
        }
        return LayoutUnit { baselineForLine(line) };
    };

    for (auto& line : m_inlineContent->displayContent().lines) {
        if (auto baseline = baselineForLineOrBlock(line))
            return baseline;
    }

    return flow().hasLineIfEmpty() ? std::make_optional(LayoutUnit { baselineForEmptyContent(flow()) }) : std::nullopt;
}

std::optional<LayoutUnit> LineLayout::lastLineBaseline() const
{
    if (!m_inlineContent) {
        // FIXME: We should really ASSERT here but table code asks for baseline even before running layout.
        // and we get here by having a LineLayout object initiated by preferred with computation.
        return { };
    }

    auto baselineForLineOrBlock = [&](auto& line) -> std::optional<LayoutUnit> {
        if (!line.hasContentfulInFlowBox())
            return { };

        if (auto* blockLevelBox = m_inlineContent->blockLevelBoxForLine(line)) {
            // For block-in-inline look for the baseline of the child box.
            CheckedRef blockRenderer = downcast<RenderBox>(*blockLevelBox->layoutBox().rendererForIntegration());
            return blockRenderer->lastLineBaseline();
        }
        return LayoutUnit { baselineForLine(line) };
    };

    for (auto& line : m_inlineContent->displayContent().lines | std::views::reverse) {
        if (auto baseline = baselineForLineOrBlock(line))
            return baseline;
    }

    return flow().hasLineIfEmpty() ? std::make_optional(LayoutUnit { baselineForEmptyContent(flow()) }) : std::nullopt;
}

LayoutUnit LineLayout::baselineForLine(const InlineDisplay::Line& line) const
{
    auto rootWritingMode = rootLayoutBox().writingMode();
    auto baseline = line.baseline();
    if (rootWritingMode.isLineInverted())
        baseline = line.lineBoxLogicalRect().height() - baseline;

    switch (rootWritingMode.blockDirection()) {
    case FlowDirection::TopToBottom:
    case FlowDirection::BottomToTop:
        return LayoutUnit { line.lineBoxTop() + baseline };
    case FlowDirection::LeftToRight:
    case FlowDirection::RightToLeft:
        return LayoutUnit { line.lineBoxLeft() + baseline };
    default:
        ASSERT_NOT_REACHED();
        return { };
    }
}

InlineIterator::TextBoxIterator LineLayout::textBoxesFor(const RenderText& renderText) const
{
    if (!m_inlineContent)
        return { };

    CheckedRef layoutBox = *renderText.layoutBox();
    auto firstIndex = m_inlineContent->firstBoxIndexForLayoutBox(layoutBox);
    if (!firstIndex)
        return { };

    return InlineIterator::textBoxFor(*m_inlineContent, *firstIndex);
}

InlineIterator::LeafBoxIterator LineLayout::boxFor(const RenderElement& renderElement) const
{
    if (!m_inlineContent)
        return { };

    CheckedRef layoutBox = *renderElement.layoutBox();
    auto firstIndex = m_inlineContent->firstBoxIndexForLayoutBox(layoutBox);
    if (!firstIndex)
        return { };

    return InlineIterator::boxFor(*m_inlineContent, *firstIndex);
}

InlineIterator::InlineBoxIterator LineLayout::firstInlineBoxFor(const RenderInline& renderInline) const
{
    if (!m_inlineContent)
        return { };

    CheckedRef layoutBox = *renderInline.layoutBox();
    auto* box = m_inlineContent->firstBoxForLayoutBox(layoutBox);
    if (!box)
        return { };

    return InlineIterator::inlineBoxFor(*m_inlineContent, *box);
}

InlineIterator::InlineBoxIterator LineLayout::firstRootInlineBox() const
{
    if (!m_inlineContent || !m_inlineContent->hasContentfulInFlowBox())
        return { };

    return InlineIterator::inlineBoxFor(*m_inlineContent, m_inlineContent->displayContent().boxes.first());
}

InlineIterator::InlineBoxIterator LineLayout::lastRootInlineBox() const
{
    if (!m_inlineContent || !m_inlineContent->hasContentfulInFlowBox())
        return { };

    return InlineIterator::inlineBoxFor(*m_inlineContent, m_inlineContent->displayContent().boxes.last());
}

InlineIterator::LineBoxIterator LineLayout::firstLineBox() const
{
    if (!m_inlineContent || !m_inlineContent->hasContentfulInFlowBox())
        return { };

    return { InlineIterator::LineBoxIteratorModernPath(*m_inlineContent, 0) };
}

InlineIterator::LineBoxIterator LineLayout::lastLineBox() const
{
    if (!m_inlineContent || !m_inlineContent->hasContentfulInFlowBox())
        return { };

    return { InlineIterator::LineBoxIteratorModernPath(*m_inlineContent, m_inlineContent->displayContent().lines.isEmpty() ? 0 : m_inlineContent->displayContent().lines.size() - 1) };
}

LayoutRect LineLayout::firstInlineBoxRect(const RenderInline& renderInline) const
{
    if (!m_inlineContent)
        return { };

    CheckedRef layoutBox = *renderInline.layoutBox();
    auto* firstBox = m_inlineContent->firstBoxForLayoutBox(layoutBox);
    if (!firstBox)
        return { };

    // FIXME: We should be able to flip the display boxes soon after the root block
    // is finished sizing in one go.
    auto firstBoxRect = Layout::toLayoutRect(firstBox->visualRectIgnoringBlockDirection());
    switch (rootLayoutBox().writingMode().blockDirection()) {
    case FlowDirection::TopToBottom:
    case FlowDirection::BottomToTop:
    case FlowDirection::LeftToRight:
        return firstBoxRect;
    case FlowDirection::RightToLeft:
        firstBoxRect.setX(flow().borderBoxWidth() - firstBoxRect.maxX());
        return firstBoxRect;
    default:
        ASSERT_NOT_REACHED();
        return firstBoxRect;
    }
}

LayoutRect LineLayout::inkOverflowBoundingBoxRectFor(const RenderInline& renderInline) const
{
    if (!m_inlineContent)
        return { };

    CheckedRef layoutBox = *renderInline.layoutBox();

    LayoutRect result;
    m_inlineContent->traverseNonRootInlineBoxes(layoutBox, [&](auto& inlineBox) {
        result.unite(Layout::toLayoutRect(inlineBox.inkOverflow()));
    });
    return result;
}

Vector<FloatRect> LineLayout::collectInlineBoxRects(const RenderInline& renderInline) const
{
    if (!m_inlineContent)
        return { };

    CheckedRef layoutBox = *renderInline.layoutBox();

    Vector<FloatRect> result;
    m_inlineContent->traverseNonRootInlineBoxes(layoutBox, [&](auto& inlineBox) {
        result.append(inlineBox.visualRectIgnoringBlockDirection());
    });
    return result;
}

static LayoutPoint NODELETE flippedContentOffsetIfNeeded(const RenderBlockFlow& root, const RenderBox& childRenderer, LayoutPoint contentOffset)
{
    if (root.writingMode().isBlockFlipped())
        return root.flipForWritingModeForChild(childRenderer, contentOffset);
    return contentOffset;
}

static LayoutRect flippedRectForWritingMode(const RenderBlockFlow& root, const FloatRect& rect)
{
    auto flippedRect = LayoutRect { rect };
    root.flipForWritingMode(flippedRect);
    return flippedRect;
}

bool LineLayout::isContentConsideredStale() const
{
    auto* rootRenderer = m_rootLayoutBox->rendererForIntegration();
    if (!rootRenderer)
        return true;
    if (rootRenderer->normalChildNeedsLayout()) {
        // FIXME: Let's bail out on needsLayout() -see webkit.org/b/304002
        return true;
    }
    if (rootRenderer->style().isSkippedRootOrSkippedContent())
        return true;
    if (m_lineDamage && m_lineDamage->hasDetachedContent())
        return true;
    return false;
}

static FloatRect visibleLineRectIncludingEllipsis(const InlineDisplay::Content& displayContent, size_t lineIndex)
{
    auto& line = displayContent.lines[lineIndex];
    if (line.isFullyTruncatedInBlockDirection())
        return { };
    if (!line.hasEllipsis() || line.hasContentAfterEllipsisBox())
        return line.inkOverflow();

    auto ellipsis = displayContent.lineEllipsis(lineIndex);
    auto rect = line.lineBoxRect();
    if (line.isLeftToRightInlineDirection()) {
        auto visibleLineBoxRight = std::min(rect.maxX(), ellipsis->visualRect.maxX());
        return { rect.location(), FloatPoint { visibleLineBoxRight, rect.maxY() } };
    }
    auto visibleLineBoxLeft = std::max(rect.x(), ellipsis->visualRect.x());
    return { FloatPoint { visibleLineBoxLeft, rect.y() }, FloatPoint { rect.maxX(), rect.maxY() } };
};

bool LineLayout::hitTest(const HitTestRequest& request, HitTestResult& result, const HitTestLocation& locationInContainer, const LayoutPoint& accumulatedOffset, HitTestAction hitTestAction, const RenderInline* layerRenderer)
{
    if (!m_inlineContent)
        return false;

    // All real inline content is foreground.
    if (hitTestAction != HitTestAction::Foreground && !m_inlineContent->hasBlockLevelBoxes())
        return false;
    if (hitTestAction == HitTestAction::BlockBackground)
        return false;

    if (isContentConsideredStale()) {
        ASSERT_NOT_REACHED();
        return false;
    }

    auto hitTestBoundingBox = locationInContainer.boundingBox();
    hitTestBoundingBox.moveBy(-accumulatedOffset);
    auto boxRange = m_inlineContent->boxesForRect(hitTestBoundingBox);

    LayerPaintScope layerPaintScope(layerRenderer);

    for (auto& box : boxRange | std::views::reverse) {
        if (!layerPaintScope.testIsIncludesAndUpdate(box))
            continue;

        bool visibleForHitTesting = request.userTriggered() ? box.isVisible() : box.isVisibleIgnoringUsedVisibility();
        if (!visibleForHitTesting)
            continue;

        auto shouldHitTestForPhase = [&] {
            switch (hitTestAction) {
            case HitTestAction::Foreground:
                // Inline boxes around block-in-inline are hit tested in block background phases.
                return !m_inlineContent->isInlineBoxWrapperForBlockLevelBox(box);
            case HitTestAction::ChildBlockBackground:
            case HitTestAction::ChildBlockBackgrounds:
                return box.isBlockLevelBox() || m_inlineContent->isInlineBoxWrapperForBlockLevelBox(box);
            case HitTestAction::Float:
                return box.isBlockLevelBox();
            case HitTestAction::BlockBackground:
                break;
            }
            ASSERT_NOT_REACHED();
            return false;
        };

        if (!shouldHitTestForPhase())
            continue;

        CheckedRef renderer = *box.layoutBox().rendererForIntegration();

        if (box.isBlockLevelBox()) {
            CheckedRef renderBox = downcast<RenderBox>(renderer.get());
            auto childHitTest = hitTestAction == HitTestAction::ChildBlockBackgrounds ? HitTestAction::ChildBlockBackground : hitTestAction;
            LayoutPoint childPoint = flippedContentOffsetIfNeeded(flow(), renderBox, accumulatedOffset);
            if (!renderBox->hasSelfPaintingLayer() && renderBox->nodeAtPoint(request, result, locationInContainer, childPoint, childHitTest))
                return true;
            continue;
        }

        if (box.isAtomicInlineBox()) {
            if (renderer->hitTest(request, result, locationInContainer, flippedContentOffsetIfNeeded(flow(), downcast<RenderBox>(renderer.get()), accumulatedOffset)))
                return true;
            continue;
        }

        auto lineRect = visibleLineRectIncludingEllipsis(m_inlineContent->displayContent(), box.lineIndex());
        auto boxRect = flippedRectForWritingMode(flow(), InlineDisplay::Box::visibleRectIgnoringBlockDirection(box, lineRect));
        boxRect.moveBy(accumulatedOffset);

        if (!locationInContainer.intersects(boxRect))
            continue;

        CheckedPtr renderElementPtr = dynamicDowncast<RenderElement>(renderer.get());
        CheckedRef elementRenderer = renderElementPtr ? *renderElementPtr : *renderer->parent();
        if (!elementRenderer->visibleToHitTesting(request))
            continue;

        renderer->updateHitTestResult(result, flow().flipForWritingMode(locationInContainer.point() - toLayoutSize(accumulatedOffset)));
        if (result.addNodeToListBasedTestResult(protect(renderer->nodeForHitTest()).get(), request, locationInContainer, boxRect) == HitTestProgress::Stop)
            return true;
    }

    return false;
}

bool LineLayout::hasBlocks() const
{
    return m_inlineContent && m_inlineContent->hasBlockLevelBoxes();
}

#if ENABLE(TREE_DEBUGGING)
// Moved unchanged from LayoutIntegrationBoxTreeUpdater.cpp: it reads only the published lines and boxes.
void showInlineContent(TextStream& stream, const InlineContent& inlineContent, size_t depth, bool isDamaged)
{
    auto& lines = inlineContent.displayContent().lines;
    auto& boxes = inlineContent.displayContent().boxes;

    for (size_t lineIndex = 0, boxIndex = 0; lineIndex < lines.size() && boxIndex < boxes.size(); ++lineIndex) {
        auto addSpacing = [&](auto& streamToUse) {
            size_t printedCharacters = 0;
            if (isDamaged)
                streamToUse << "           -+";
            else
                streamToUse << "           --";
            while (++printedCharacters <= depth * 2)
                streamToUse << " ";

        };
        addSpacing(stream);
        auto& line = lines[lineIndex];
        stream << "line at (" << line.lineBoxLeft() << "," << line.lineBoxTop() << ") size (" << line.lineBoxRight() - line.lineBoxLeft() << "x" << line.lineBoxBottom() - line.lineBoxTop() << ") baseline (" << line.baseline() << ") enclosing top (" << line.enclosingContentLogicalTop() << ") bottom (" << line.enclosingContentLogicalBottom() << ") ";
        if (line.hasEllipsis())
            stream << "truncated with ellipsis.";
        stream.nextLine();

        addSpacing(stream);

        auto& rootInlineBox = boxes[boxIndex++];
        auto rootInlineBoxRect = rootInlineBox.visualRectIgnoringBlockDirection();
        stream << "  ";
        stream << "Root inline box at (" << rootInlineBoxRect.x() << "," << rootInlineBoxRect.y() << ")" << " size (" << rootInlineBoxRect.width() << "x" << rootInlineBoxRect.height() << ")";
        stream.nextLine();

        auto inlineBoxStream = TextStream { TextStream::LineMode::MultipleLine, TextStream::Formatting::SVGStyleRect };
        auto runStream = TextStream { TextStream::LineMode::MultipleLine, TextStream::Formatting::SVGStyleRect };
        for (; boxIndex < boxes.size(); ++boxIndex) {
            auto& box = boxes[boxIndex];
            if (box.lineIndex() != lineIndex)
                break;

            if (box.isNonRootInlineBox()) {
                addSpacing(inlineBoxStream);
                inlineBoxStream << "  ";

                for (auto* ancestor = &box.layoutBox(); ancestor != &rootInlineBox.layoutBox(); ancestor = &ancestor->parent())
                    inlineBoxStream << "  ";
                auto rect = box.visualRectIgnoringBlockDirection();
                inlineBoxStream << "Inline box at (" << rect.x() << "," << rect.y() << ") size (" << rect.width() << "x" << rect.height() << ")";
                if (isDamaged)
                    inlineBoxStream << " (renderer may be damaged)";
                else
                    inlineBoxStream << " renderer->(" << box.layoutBox().rendererForIntegration() << ")";
                inlineBoxStream.nextLine();
            } else {
                addSpacing(runStream);
                runStream << "    ";

                if (box.isText())
                    runStream << "Text";
                else if (box.isWordSeparator())
                    runStream << "Word separator";
                else if (box.isLineBreak())
                    runStream << "Line break";
                else if (box.isAtomicInlineBox())
                    runStream << "Atomic box";
                else if (box.isBlockLevelBox())
                    runStream << "Block level box";
                else if (box.isGenericInlineLevelBox())
                    runStream << "Generic inline level box";
                runStream << " at (" << box.left() << "," << box.top() << ") size " << box.width() << "x" << box.height();
                if (box.isText())
                    runStream << " run(" << box.text().start() << ", " << box.text().end() << ")";
                if (isDamaged)
                    runStream << " (renderer may be damaged)";
                else
                    runStream << " renderer->(" << box.layoutBox().rendererForIntegration() << ")";
                runStream.nextLine();
            }
        }

        stream << inlineBoxStream.release();

        addSpacing(stream);
        stream << "  ";
        stream << "Run(s):";
        stream.nextLine();

        stream << runStream.release();
    }
}

void LineLayout::outputLineTree(WTF::TextStream& stream, size_t depth) const
{
    if (m_inlineContent)
        showInlineContent(stream, *m_inlineContent, depth, isDamaged());
}
#endif

} // namespace LayoutIntegration

LineLayoutStageBundle::LineLayoutStageBundle(RenderStageServices& services)
    : context(services)
    , layout(services.family<LineLayoutLayoutClient>())
{
}

// The typed client is shared by the line layouts of a services context (a few bundles at most, the last
// used one is remembered): a request resolves the services of a renderer, then the bundle of those, then
// asks the handle, which yields no client once its service was detached, shut down or replaced.
static LineLayoutStageBundle& lineLayoutStageBundle(RenderStageServices& services)
{
    static NeverDestroyed<Vector<std::unique_ptr<LineLayoutStageBundle>>> bundles;
    static LineLayoutStageBundle* last = nullptr;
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
    bundles->append(makeUnique<LineLayoutStageBundle>(services));
    last = bundles->last().get();
    return *last;
}

static LineLayoutLayoutClient* lineLayoutLayoutClientIfAvailable(const RenderObject& renderer)
{
    auto* services = renderStageServices(renderer);
    return services ? lineLayoutStageBundle(*services).layout.get() : nullptr;
}

// The eight operations below are asked by tree code: style changes, tree edits and geometry queries of
// renderers. Where their layout service is installed they run it. In a context that never had a layout
// service nothing was ever laid out there, so each has a truthful answer that needs no layout code
// ("none": no box geometry, no lines that could be repaired in place) and a tree can be created, styled,
// edited and destroyed without a layout engine. A context whose layout service was detached while the
// tree lives may still hold lines and layout boxes, and nothing is left that can read or update them:
// that is a lifetime violation (a layout service must outlive the renderers it laid out), and it stops
// instead of answering wrongly or leaving stale state behind.
static LineLayoutLayoutClient* lineLayoutLayoutClientUnlessNeverInstalled(const RenderObject& renderer)
{
    if (auto* client = lineLayoutLayoutClientIfAvailable(renderer))
        return client;
    auto* services = renderStageServices(renderer);
    RELEASE_ASSERT_WITH_MESSAGE(!services || !services->wasDetached(RenderStageKind::Layout), "LineLayout needs the layout service that was detached");
    return nullptr;
}

// An operation on a LineLayout asks the services of the block the lines belong to. The root layout box
// names that block for as long as the block's layout attachment lives, and the layout service takes the
// lines down before it detaches the attachment (RenderBlockFlow::detachLineLayout). Lines whose root box
// has no block were kept past their layout service: the same lifetime violation, and it stops here
// instead of reading through a null renderer.
static LineLayoutLayoutClient* lineLayoutLayoutClientForLinesOf(const Layout::ElementBox& rootLayoutBox)
{
    auto* block = rootLayoutBox.rendererForIntegration();
    RELEASE_ASSERT_WITH_MESSAGE(block, "LineLayout outlived the layout attachment of its block");
    return lineLayoutLayoutClientUnlessNeverInstalled(*block);
}

namespace LayoutIntegration {

// Forwarding members: the original signatures stay here for the tree code that calls them
// (RenderBlockFlow, RenderInline, RenderButton and the render tree builder); the bodies are
// LineLayout::<name>Implementation in layout/algorithms/g5/modern/LineLayoutLayout.cpp.

// Without layout no renderer has a box with geometry in these lines.
bool LineLayout::contains(const RenderElement& renderer) const
{
    auto* client = lineLayoutLayoutClientForLinesOf(rootLayoutBox());
    return client && client->contains(*this, renderer);
}

// Without layout an inline box has no border box on any line: the empty rectangle.
LayoutRect LineLayout::enclosingBorderBoxRectFor(const RenderInline& renderInline) const
{
    auto* client = lineLayoutLayoutClientForLinesOf(rootLayoutBox());
    return client ? client->enclosingBorderBoxRectFor(*this, renderInline) : LayoutRect { };
}

// A style change copies the new style to the renderer's layout box. Without layout no layout box was
// built, so there is no copy to bring up to date.
void LineLayout::updateStyle(const RenderObject& renderer)
{
    if (auto* client = lineLayoutLayoutClientUnlessNeverInstalled(renderer))
        client->updateStyle(renderer);
}

// The two style notifications return whether the lines can be repaired in place. Without layout there
// is nothing to repair: "no", which makes the next layout build the lines again.
bool LineLayout::rootStyleWillChange(const RenderBlockFlow& root, const Style::ComputedStyle& newStyle)
{
    auto* client = lineLayoutLayoutClientForLinesOf(rootLayoutBox());
    return client && client->rootStyleWillChange(*this, root, newStyle);
}

bool LineLayout::styleWillChange(const RenderElement& renderer, const Style::ComputedStyle& newStyle, Style::Difference diff)
{
    auto* client = lineLayoutLayoutClientForLinesOf(rootLayoutBox());
    return client && client->styleWillChange(*this, renderer, newStyle, diff);
}

// Tree edits. Without layout the lines cannot take an inserted or removed renderer in place: they are
// to be dropped ("yes" here, "not repaired" from the two below), and the next layout builds them again.
bool LineLayout::shouldInvalidateLineLayoutAfterTreeMutation(const RenderBlockFlow& parent, const RenderObject& renderer, const LineLayout& lineLayout, bool isRemoval)
{
    auto* client = lineLayoutLayoutClientUnlessNeverInstalled(parent);
    return !client || client->shouldInvalidateLineLayoutAfterTreeMutation(parent, renderer, lineLayout, isRemoval);
}

bool LineLayout::insertedIntoTree(const RenderElement& parent, RenderObject& child)
{
    auto* client = lineLayoutLayoutClientForLinesOf(rootLayoutBox());
    return client && client->insertedIntoTree(*this, parent, child);
}

bool LineLayout::removedFromTree(const RenderElement& parent, RenderObject& child)
{
    auto* client = lineLayoutLayoutClientForLinesOf(rootLayoutBox());
    return client && client->removedFromTree(*this, parent, child);
}

} // namespace LayoutIntegration
} // namespace WebCore
