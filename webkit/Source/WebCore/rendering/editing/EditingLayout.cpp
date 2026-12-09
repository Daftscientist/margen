/*
 * Copyright (C) 2004-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2015 Google Inc. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE. 
 */

#include "config.h"
#include "Editing.h"

#include "EditingLayout.h"
#include "AXNotificationSink.h"
#include "DocumentEditing.h"
#include "EditableRootWalk.h"
#include "CachedImage.h"
#include "ContainerNodeInlines.h"
#include "EditingInlines.h"
#include "ElementChildIteratorInlines.h"
#include "ElementInlines.h"
#include "ElementRareData.h"
#include "GraphicsLayer.h"
#include "HTMLBodyElement.h"
#include "HTMLDListElement.h"
#include "HTMLDivElement.h"
#include "HTMLElementFactory.h"
#include "HTMLImageElement.h"
#include "HTMLInterchange.h"
#include "HTMLLIElement.h"
#include "HTMLNames.h"
#include "HTMLOListElement.h"
#include "HTMLParagraphElement.h"
#include "HTMLPictureElement.h"
#include "HTMLSpanElement.h"
#include "HTMLTableElement.h"
#include "HTMLTextFormControlElement.h"
#include "HTMLUListElement.h"
#include "HitTestSource.h"
#include "ImageOverlay.h"
#include "NodeTraversal.h"
#include "PositionIterator.h"
#include "PositionLayout.h"
#include "Range.h"
#include "RenderBlock.h"
#include "RenderElement.h"
#include "RenderLayer.h"
#include "RenderLayerBacking.h"
#include "RenderObjectInlines.h"
#include "RenderTableCell.h"
#include "RenderTextControlSingleLine.h"
#include "RenderTextFragment.h"
#include "RenderedPosition.h"
#include "ShadowRoot.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "Text.h"
#include "TextControlInnerElements.h"
#include "TextIterator.h"
#include "VisibleSelectionLayout.h"
#include "VisibleUnits.h"
#include "WritingMode.h"
#include <wtf/Assertions.h>
#include <wtf/IterationStatus.h>
#include <wtf/StdLibExtras.h>
#include <wtf/text/StringBuilder.h>
#include <wtf/unicode/CharacterNames.h>

namespace WebCore {

using namespace HTMLNames;

Position nextCandidate(const Position& position, AllowUserSelectNone allowUserSelectNone)
{
    for (PositionIterator nextPosition = position; !nextPosition.atEnd(); ) {
        nextPosition.increment();
        if (isCandidate(nextPosition, allowUserSelectNone))
            return nextPosition;
    }
    return { };
}

Position nextVisuallyDistinctCandidate(const Position& position, SkipDisplayContents skipDisplayContents)
{
    // FIXME: Use PositionIterator instead.
    Position nextPosition = position;
    Position downstreamStart = downstream(nextPosition);
    while (!nextPosition.atEndOfTree()) {
        nextPosition = nextPosition.next(Character);
        if (isCandidate(nextPosition) && downstream(nextPosition) != downstreamStart)
            return nextPosition;
        if (RefPtr node = nextPosition.containerNode()) {
            if (!node->renderer()) {
                if (skipDisplayContents == SkipDisplayContents::No) {
                    if (auto element = dynamicDowncast<Element>(node); element && element->hasDisplayContents())
                        continue;
                }
                nextPosition = lastPositionInOrAfterNode(node.get());
            }
        }
    }
    return { };
}

Position previousCandidate(const Position& position, AllowUserSelectNone allowUserSelectNone)
{
    PositionIterator previousPosition = position;
    while (!previousPosition.atStart()) {
        previousPosition.decrement();
        if (isCandidate(previousPosition, allowUserSelectNone))
            return previousPosition;
    }
    return { };
}

Position previousVisuallyDistinctCandidate(const Position& position)
{
    // FIXME: Use PositionIterator instead.
    Position previousPosition = position;
    Position downstreamStart = downstream(previousPosition);
    while (!previousPosition.atStartOfTree()) {
        previousPosition = previousPosition.previous(Character);
        if (isCandidate(previousPosition) && downstream(previousPosition) != downstreamStart)
            return previousPosition;
        if (RefPtr node = previousPosition.containerNode()) {
            if (!node->renderer())
                previousPosition = firstPositionInOrBeforeNode(node.get());
        }
    }
    return { };
}

TextDirection directionOfEnclosingBlock(const Position& position)
{
    auto block = enclosingBlock(protect(position.containerNode()));
    if (!block)
        return TextDirection::LTR;
    CheckedPtr renderer = block->renderer();
    if (!renderer)
        return TextDirection::LTR;
    return renderer->writingMode().bidiDirection();
}

RefPtr<Element> isFirstPositionAfterTable(const VisiblePosition& position)
{
    Position upstream(WebCore::upstream(position.deepEquivalent()));
    RefPtr node = upstream.deprecatedNode();
    if (!node)
        return nullptr;
    CheckedPtr renderer = node->renderer();
    if (!renderer || !renderer->isRenderTable() || !upstream.atLastEditingPositionForNode())
        return nullptr;
    return downcast<Element>(node.releaseNonNull());
}

RefPtr<Element> isLastPositionBeforeTable(const VisiblePosition& position)
{
    Position downstream(WebCore::downstream(position.deepEquivalent()));
    RefPtr node = downstream.deprecatedNode();
    if (!node)
        return nullptr;
    CheckedPtr renderer = node->renderer();
    if (!renderer || !renderer->isRenderTable() || !downstream.atFirstEditingPositionForNode())
        return nullptr;
    return downcast<Element>(node.releaseNonNull());
}

// Returns the visible position at the beginning of a node
VisiblePosition visiblePositionBeforeNode(Node& node)
{
    if (node.hasChildNodes())
        return VisiblePosition(firstPositionInOrBeforeNode(&node));
    ASSERT(node.parentNode());
    ASSERT(!node.parentNode()->isShadowRoot());
    return positionInParentBeforeNode(node);
}

// Returns the visible position at the ending of a node
VisiblePosition visiblePositionAfterNode(Node& node)
{
    if (node.hasChildNodes())
        return VisiblePosition(lastPositionInOrAfterNode(&node));
    ASSERT(node.parentNode());
    ASSERT(!node.parentNode()->isShadowRoot());
    return positionInParentAfterNode(node);
}

VisiblePosition closestEditablePositionInElementForAbsolutePoint(const Element& element, const IntPoint& point)
{
    if (!element.isConnected() || !element.document().boundHost())
        return { };

    Ref<const Element> protectedElement { element };
    protect(element.document())->updateLayoutIgnorePendingStylesheets();

    CheckedPtr renderer = element.renderer();
    // Look at the inner element of a form control, not the control itself, as it is the editable part.
    if (RefPtr formControlElement = dynamicDowncast<HTMLTextFormControlElement>(element)) {
        if (!formControlElement->isInnerTextElementEditable())
            return { };
        if (RefPtr innerTextElement = formControlElement->innerTextElement())
            renderer = innerTextElement->renderer();
    }
    if (!renderer)
        return { };
    auto absoluteBoundingBox = renderer->absoluteBoundingBoxRect();
    auto constrainedAbsolutePoint = point.constrainedBetween(absoluteBoundingBox.minXMinYCorner(), absoluteBoundingBox.maxXMaxYCorner());
    auto localPoint = renderer->absoluteToLocal(constrainedAbsolutePoint, MapCoordinatesMode::UseTransforms);
    auto visiblePosition = renderer->visiblePositionForPoint(flooredLayoutPoint(localPoint), HitTestSource::User);
    return isEditablePosition(visiblePosition.deepEquivalent()) ? visiblePosition : VisiblePosition { };
}

// FIXME: This function should not need to call isStartOfParagraph/isEndOfParagraph.
RefPtr<Node> enclosingEmptyListItem(const VisiblePosition& position)
{
    // Check that position is on a line by itself inside a list item
    RefPtr listChildNode = enclosingListChild(protect(position.deepEquivalent().deprecatedNode()).get());
    if (!listChildNode || !isStartOfParagraph(position) || !isEndOfParagraph(position))
        return nullptr;

    VisiblePosition firstInListChild(firstPositionInOrBeforeNode(listChildNode.get()));
    VisiblePosition lastInListChild(lastPositionInOrAfterNode(listChildNode.get()));

    if (firstInListChild != position || lastInListChild != position)
        return nullptr;

    return listChildNode;
}

bool isEmptyTableCell(const Node* node)
{
    // Returns true IFF the passed in node is one of:
    //   .) a table cell with no children,
    //   .) a table cell with a single BR child, and which has no other child renderers, including :before and :after renderers
    //   .) the BR child of such a table cell

    // Find rendered node
    while (node && !node->renderer())
        node = node->parentNode();
    if (!node)
        return false;

    // Make sure the rendered node is a table cell or <br>.
    // If it's a <br>, then the parent node has to be a table cell.
    CheckedPtr renderer = node->renderer();
    if (renderer->isBR()) {
        renderer = renderer->parent();
        if (!renderer)
            return false;
    }
    CheckedPtr renderTableCell = dynamicDowncast<RenderTableCell>(*renderer);
    if (!renderTableCell)
        return false;

    // Check that the table cell contains no child renderers except for perhaps a single <br>.
    CheckedPtr childRenderer = renderTableCell->firstChild();
    if (!childRenderer)
        return true;
    if (!childRenderer->isBR())
        return false;
    return !childRenderer->nextSibling();
}

int caretMinOffset(const Node& node)
{
    CheckedPtr renderer = node.renderer();
    ASSERT(!node.isCharacterDataNode() || !renderer || renderer->isRenderText());

    if (renderer && renderer->isRenderText())
        return renderer->caretMinOffset();

    if (auto* pictureElement = dynamicDowncast<HTMLPictureElement>(node)) {
        if (auto* firstImage = childrenOfType<HTMLImageElement>(*pictureElement).first())
            return firstImage->computeNodeIndex();
    }

    return 0;
}

// If a node can contain candidates for VisiblePositions, return the offset of the last candidate, otherwise 
// return the number of children for container nodes and the length for unrendered text nodes.
int caretMaxOffset(const Node& node)
{
    // For rendered text nodes, return the last position that a caret could occupy.
    if (auto* text = dynamicDowncast<Text>(node)) {
        if (CheckedPtr renderer = text->renderer())
            return convertOffsetInTextFragmentToNodeOffset(*renderer, renderer->caretMaxOffset());
    }
    return lastOffsetForEditing(node);
}

unsigned convertOffsetInTextFragmentToNodeOffset(const RenderObject& renderer, unsigned offset)
{
    if (auto* textFragment = dynamicDowncast<RenderTextFragment>(renderer); textFragment && textFragment->firstLetter())
        return offset + textFragment->start();
    return offset;
}

unsigned convertNodeOffsetToOffsetInTextFragment(const RenderObject& renderer, unsigned offset)
{
    if (auto* textFragment = dynamicDowncast<RenderTextFragment>(renderer); textFragment && textFragment->firstLetter() && offset >= textFragment->start())
        return offset - textFragment->start();
    return offset;
}

bool lineBreakExistsAtVisiblePosition(const VisiblePosition& position)
{
    return lineBreakExistsAtPosition(downstream(position.deepEquivalent()));
}

bool lineBreakExistsAtPosition(const Position& position)
{
    if (position.isNull())
        return false;

    if (position.anchorNode()->hasTagName(brTag) && position.atFirstEditingPositionForNode())
        return true;

    if (!position.anchorNode()->renderer())
        return false;

    RefPtr textNode = dynamicDowncast<Text>(*position.anchorNode());
    if (!textNode || !textNode->renderer()->style().preserveNewline())
        return false;

    unsigned offset = position.offsetInContainerNode();
    return offset < textNode->length() && textNode->data()[offset] == '\n';
}

// Modifies selections that have an end point at the edge of a table
// that contains the other endpoint so that they don't confuse
// code that iterates over selected paragraphs.
VisibleSelection selectionForParagraphIteration(const VisibleSelection& original)
{
    VisibleSelection newSelection(original);
    VisiblePosition startOfSelection(visibleStartOf(newSelection));
    VisiblePosition endOfSelection(visibleEndOf(newSelection));
    
    // If the end of the selection to modify is just after a table, and
    // if the start of the selection is inside that table, then the last paragraph
    // that we'll want modify is the last one inside the table, not the table itself
    // (a table is itself a paragraph).
    if (RefPtr table = isFirstPositionAfterTable(endOfSelection)) {
        if (startOfSelection.deepEquivalent().deprecatedNode()->isDescendantOf(*table))
            newSelection = VisibleSelection(startOfSelection, endOfSelection.previous(CannotCrossEditingBoundary));
    }
    
    // If the start of the selection to modify is just before a table,
    // and if the end of the selection is inside that table, then the first paragraph
    // we'll want to modify is the first one inside the table, not the paragraph
    // containing the table itself.
    if (RefPtr table = isLastPositionBeforeTable(startOfSelection)) {
        if (endOfSelection.deepEquivalent().deprecatedNode()->isDescendantOf(*table))
            newSelection = VisibleSelection(startOfSelection.next(CannotCrossEditingBoundary), endOfSelection);
    }
    
    return newSelection;
}

// FIXME: indexForVisiblePosition and visiblePositionForIndex use TextIterators to convert between
// VisiblePositions and indices. But TextIterator iteration using TextIteratorBehavior::EmitsCharactersBetweenAllVisiblePositions
// does not exactly match VisiblePosition iteration, so using them to preserve a selection during an editing
// opertion is unreliable. TextIterator's TextIteratorBehavior::EmitsCharactersBetweenAllVisiblePositions mode needs to be fixed,
// or these functions need to be changed to iterate using actual VisiblePositions.
// FIXME: Deploy these functions everywhere that TextIterators are used to convert between VisiblePositions and indices.
int indexForVisiblePosition(const VisiblePosition& visiblePosition, RefPtr<ContainerNode>& scope)
{
    if (visiblePosition.isNull())
        return 0;

    auto position = visiblePosition.deepEquivalent();
    Ref document = *position.document();

    auto editableRoot = highestEditableRoot(position, AXNotificationSink::accessibilityEnabled() ? HasEditableAXRole : ContentIsEditable);
    if (editableRoot && !document->inDesignMode())
        scope = editableRoot;
    else {
        if (position.containerNode()->isInShadowTree())
            scope = position.containerNode()->containingShadowRoot();
        else
            scope = WTF::move(document);
    }

    auto range = *makeSimpleRange(makeBoundaryPointBeforeNodeContents(*scope), position);
    return characterCount(range, TextIteratorBehavior::EmitsCharactersBetweenAllVisiblePositions);
}

// FIXME: Merge this function with the one above.
int indexForVisiblePosition(Node& node, const VisiblePosition& visiblePosition, TextIteratorBehaviors behaviors)
{
    if (visiblePosition.isNull())
        return 0;

    auto range = makeSimpleRange(makeBoundaryPointBeforeNodeContents(node), visiblePosition);
    return range ? characterCount(*range, behaviors) : 0;
}

VisiblePosition visiblePositionForPositionWithOffset(const VisiblePosition& position, int offset)
{
    RefPtr<ContainerNode> root;
    unsigned startIndex = indexForVisiblePosition(position, root);
    if (!root)
        return { };

    return visiblePositionForIndex(startIndex + offset, root.get());
}

VisiblePosition visiblePositionForIndex(int index, Node* scope, TextIteratorBehaviors behaviors, AllowUserSelectNone allowUserSelectNone)
{
    if (!scope)
        return { };
    return { makeDeprecatedLegacyPosition(resolveCharacterLocation(makeRangeSelectingNodeContents(*scope), index, behaviors)), VisiblePosition::defaultAffinity, allowUserSelectNone };
}

VisiblePosition visiblePositionForIndexUsingCharacterIterator(Node& node, int index)
{
    if (index <= 0)
        return { firstPositionInOrBeforeNode(&node) };

    auto range = makeRangeSelectingNodeContents(node);
    CharacterIterator it(range);
    if (!it.atEnd())
        it.advance(index - 1);

    if (!it.atEnd() && it.text().length() == 1 && it.text()[0] == '\n') {
        // FIXME: workaround for collapsed range (where only start position is correct) emitted for some emitted newlines.
        it.advance(1);
        if (!it.atEnd())
            return { makeDeprecatedLegacyPosition(it.range().start) };
    }

    return { makeDeprecatedLegacyPosition((it.atEnd() ? range : it.range()).end), Affinity::Upstream };
}

// Determines whether two positions are visibly next to each other (first then second)
// while ignoring whitespaces and unrendered nodes
static bool isVisiblyAdjacent(const Position& first, const Position& second)
{
    return VisiblePosition(first) == VisiblePosition(upstream(second));
}

Position adjustedSelectionStartForStyleComputation(const VisibleSelection& selection)
{
    // This function is used by range style computations to avoid bugs like:
    // <rdar://problem/4017641> REGRESSION (Mail): you can only bold/unbold a selection starting from end of line once
    // It is important to skip certain irrelevant content at the start of the selection, so we do not wind up 
    // with a spurious "mixed" style.

    auto visiblePosition = visibleStartOf(selection);
    if (visiblePosition.isNull())
        return { };

    // if the selection is a caret, just return the position, since the style
    // behind us is relevant
    if (selection.isCaret())
        return visiblePosition.deepEquivalent();

    // if the selection starts just before a paragraph break, skip over it
    if (isEndOfParagraph(visiblePosition))
        return downstream(visiblePosition.next().deepEquivalent());

    // otherwise, make sure to be at the start of the first selected node,
    // instead of possibly at the end of the last node before the selection
    return downstream(visiblePosition.deepEquivalent());
}

static inline bool caretRendersInsideNode(const Node& node)
{
    return !isRenderedTable(&node) && !editingIgnoresContent(node);
}

RenderBlock* rendererForCaretPainting(const Node* node)
{
    if (!node)
        return nullptr;

    SUPPRESS_UNCHECKED_LOCAL auto* renderer = node->renderer();
    if (!renderer)
        return nullptr;

    // If caretNode is a block and caret is inside it, then caret should be painted by that block.
    if (SUPPRESS_UNCHECKED_LOCAL auto* blockFlow = dynamicDowncast<RenderBlockFlow>(*renderer)) {
        if (caretRendersInsideNode(*node))
            return blockFlow;
    }
    return renderer->containingBlock();
}

LayoutRect localCaretRectInRendererForCaretPainting(const VisiblePosition& caretPosition, RenderBlock*& caretPainter)
{
    if (caretPosition.isNull())
        return LayoutRect();
    ASSERT(caretPosition.deepEquivalent().deprecatedNode()->renderer());
    auto [localRect, renderer] = caretPosition.localCaretRect();
    return localCaretRectInRendererForRect(localRect, protect(caretPosition.deepEquivalent().deprecatedNode()), renderer.get(), caretPainter);
}

LayoutRect localCaretRectInRendererForRect(LayoutRect& localRect, Node* node, RenderObject* renderer, RenderBlock*& caretPainter)
{
    // Get the renderer that will be responsible for painting the caret
    // (which is either the renderer we just found, or one of its containers).
    caretPainter = rendererForCaretPainting(node);

    // Compute an offset between the renderer and the caretPainter.
    while (renderer != caretPainter) {
        CheckedPtr containerObject = renderer->container();
        if (!containerObject)
            return LayoutRect();
        localRect.move(renderer->offsetFromContainer(*containerObject, localRect.location()));
        renderer = containerObject.get();
    }

    return localRect;
}

IntRect absoluteBoundsForLocalCaretRect(RenderBlock* rendererForCaretPainting, const LayoutRect& rect, bool* insideFixed)
{
    if (insideFixed)
        *insideFixed = false;

    if (!rendererForCaretPainting || rect.isEmpty())
        return IntRect();

    LayoutRect localRect(rect);
    rendererForCaretPainting->flipForWritingMode(localRect);
    return rendererForCaretPainting->localToAbsoluteQuad(FloatRect(localRect), MapCoordinatesMode::UseTransforms, insideFixed).enclosingBoundingBox();
}

HashSet<Ref<HTMLImageElement>> visibleImageElementsInRangeWithNonLoadedImages(const SimpleRange& range)
{
    HashSet<Ref<HTMLImageElement>> result;
    for (TextIterator iterator(range); !iterator.atEnd(); iterator.advance()) {
        RefPtr imageElement = dynamicDowncast<HTMLImageElement>(iterator.node());
        if (!imageElement)
            continue;

        RefPtr cachedImage = imageElement->cachedImage();
        if (cachedImage && cachedImage->isLoading())
            result.add(imageElement.releaseNonNull());
    }
    return result;
}

enum class RangeEndpointsToAdjust : uint8_t {
    Start = 1 << 0,
    End = 1 << 1,
};

static std::optional<unsigned> visualDistanceOnSameLine(const RenderedPosition& first, const RenderedPosition& second)
{
    if (first.isNull() || second.isNull())
        return std::nullopt;

    if (first.box() == second.box())
        return std::max(first.offset(), second.offset()) - std::min(first.offset(), second.offset());

    enum class VisualBoundary : bool { Left, Right };
    auto distanceFromOffsetToVisualBoundary = [](const RenderedPosition& position, VisualBoundary boundary) {
        auto box = position.box();
        auto offset = position.offset();
        return (boundary == VisualBoundary::Left) == (box->direction() == TextDirection::LTR)
            ? std::max(box->minimumCaretOffset(), offset) - box->minimumCaretOffset()
            : std::max(box->maximumCaretOffset(), offset) - offset;
    };

    unsigned distance = 0;
    bool foundFirst = false;
    bool foundSecond = false;
    for (auto box = first.lineBox()->lineLeftmostLeafBox(); box; box = box->nextLineRightwardOnLine()) {
        if (box == first.box()) {
            distance += distanceFromOffsetToVisualBoundary(first, foundSecond ? VisualBoundary::Left : VisualBoundary::Right);
            foundFirst = true;
        } else if (box == second.box()) {
            distance += distanceFromOffsetToVisualBoundary(second, foundFirst ? VisualBoundary::Left : VisualBoundary::Right);
            foundSecond = true;
        } else if (foundFirst || foundSecond)
            distance += box->maximumCaretOffset() - box->minimumCaretOffset();

        if (foundFirst && foundSecond)
            return distance;
    }

    return std::nullopt;
}

static std::optional<BoundaryPoint> findBidiBoundary(const RenderedPosition& position, unsigned bidiLevel, SelectionExtentMovement movement, TextDirection selectionDirection)
{
    auto leftBoundary = position.leftBoundaryOfBidiRun(bidiLevel);
    auto rightBoundary = position.rightBoundaryOfBidiRun(bidiLevel);

    bool moveLeft = [&] {
        switch (movement) {
        case SelectionExtentMovement::Left:
            return true;
        case SelectionExtentMovement::Right:
            return false;
        case SelectionExtentMovement::Closest: {
            auto distanceToLeft = visualDistanceOnSameLine(position, leftBoundary);
            if (!distanceToLeft)
                return false;

            auto distanceToRight = visualDistanceOnSameLine(position, rightBoundary);
            if (!distanceToRight)
                return true;

            return *distanceToLeft < *distanceToRight;
        }
        }
        ASSERT_NOT_REACHED();
        return false;
    }();
    // This looks unintuitive, but is necessary to ensure that the boundary is moved
    // (visually) to the left or right, respectively, in both LTR and RTL paragraphs.
    return (position.box()->direction() == selectionDirection) == moveLeft ? leftBoundary.boundaryPoint() : rightBoundary.boundaryPoint();
}

enum class BoxIterationDirection : bool { SameAsLine, OppositeOfLine };
static InlineIterator::LeafBoxIterator advanceInDirection(InlineIterator::LeafBoxIterator box, TextDirection direction, BoxIterationDirection iterationDirection)
{
    bool shouldMoveRight = (iterationDirection == BoxIterationDirection::SameAsLine) == (direction == TextDirection::LTR);
    return shouldMoveRight ? box->nextLineRightwardOnLine() : box->nextLineLeftwardOnLine();
}

static void forEachRenderedBoxBetween(const RenderedPosition& first, const RenderedPosition& second, NOESCAPE const Function<IterationStatus(InlineIterator::LeafBoxIterator)>& callback)
{
    if (first.isNull()) {
        ASSERT_NOT_REACHED();
        return;
    }

    if (second.isNull()) {
        ASSERT_NOT_REACHED();
        return;
    }

    if (first.lineBox().atEnd()) {
        ASSERT_NOT_REACHED();
        return;
    }

    if (first.box() == second.box()) {
        callback(first.box());
        return;
    }

    bool foundOneEndpoint = false;
    for (auto box = first.lineBox()->lineLeftmostLeafBox(); box; box = box->nextLineRightwardOnLine()) {
        bool atFirstEndpoint = box == first.box();
        bool atSecondEndpoint = box == second.box();
        bool atEndpoint = atFirstEndpoint || atSecondEndpoint;
        bool atLastEndpoint = atEndpoint && foundOneEndpoint;
        if (!atEndpoint && !foundOneEndpoint)
            continue;

        foundOneEndpoint = true;

        bool shouldSkipBox = [&] {
            if (!atEndpoint)
                return false;

            auto& position = (atFirstEndpoint ? first : second);
            return atLastEndpoint ? position.atLeftmostOffsetInBox() : position.atRightmostOffsetInBox();
        }();

        if (shouldSkipBox)
            continue;

        if (callback(box) == IterationStatus::Done)
            return;

        if (atLastEndpoint)
            return;
    }
}

PositionRange positionsForRange(const SimpleRange& range)
{
    return {
        downstream(makeContainerOffsetPosition(range.start)),
        upstream(makeContainerOffsetPosition(range.end))
    };
}

static InlineIterator::LeafBoxIterator boxWithMinimumBidiLevelBetween(const RenderedPosition& start, const RenderedPosition& end)
{
    InlineIterator::LeafBoxIterator result;
    forEachRenderedBoxBetween(start, end, [&](auto box) {
        if (!result || box->bidiLevel() < result->bidiLevel())
            result = box;
        return IterationStatus::Continue;
    });
    return result;
}

TextDirection primaryDirectionForSingleLineRange(const Position& start, const Position& end)
{
    ASSERT(inSameLine(start, end));

    RenderedPosition renderedStart { start, Affinity::Downstream };
    RenderedPosition renderedEnd { end, Affinity::Upstream };

    auto direction = primaryDirection(start);
    if (renderedStart.isNull() || renderedEnd.isNull())
        return direction;

    if (auto box = boxWithMinimumBidiLevelBetween(renderedStart, renderedEnd))
        return box->direction();

    return direction;
}

static std::optional<SimpleRange> makeVisuallyContiguousIfNeeded(const SimpleRange& range, OptionSet<RangeEndpointsToAdjust> endpoints, SelectionExtentMovement movement)
{
    if (range.collapsed())
        return std::nullopt;

    auto [start, end] = positionsForRange(range);
    auto firstLineDirection = TextDirection::LTR;
    RenderedPosition renderedStart { start };
    if (renderedStart.isNull() || renderedStart.lineBox().atEnd())
        return std::nullopt;

    auto lastLineDirection = TextDirection::LTR;
    RenderedPosition renderedEnd { end };
    if (renderedEnd.isNull() || renderedEnd.lineBox().atEnd())
        return std::nullopt;

    if (renderedStart.box() == renderedEnd.box())
        return std::nullopt;

    auto bidiLevelAtStart = renderedStart.box()->bidiLevel();
    auto bidiLevelAtEnd = renderedEnd.box()->bidiLevel();
    auto targetBidiLevelAtStart = bidiLevelAtStart;
    auto targetBidiLevelAtEnd = bidiLevelAtEnd;
    std::optional<BoundaryPoint> adjustedStart;
    std::optional<BoundaryPoint> adjustedEnd;
    if (inSameLine(start, end)) {
        if (auto box = boxWithMinimumBidiLevelBetween(renderedStart, renderedEnd)) {
            targetBidiLevelAtStart = box->bidiLevel();
            targetBidiLevelAtEnd = targetBidiLevelAtStart;
            firstLineDirection = box->direction();
            lastLineDirection = firstLineDirection;
        }
    } else {
        bool firstLineOnlyContainsSelectedTextInOppositeDirection = true;
        firstLineDirection = primaryDirection(start);
        std::optional<BoundaryPoint> firstPositionForSelectedTextInOppositeDirectionOnFirstLine;
        for (auto box = renderedStart.box(); box; box = advanceInDirection(box, firstLineDirection, BoxIterationDirection::SameAsLine)) {
            targetBidiLevelAtStart = std::min(targetBidiLevelAtStart, box->bidiLevel());

            if (box->direction() == firstLineDirection)
                firstLineOnlyContainsSelectedTextInOppositeDirection = false;

            if (!firstLineOnlyContainsSelectedTextInOppositeDirection)
                continue;

            if (RefPtr node = box->renderer().node()) {
                if (box->isText())
                    firstPositionForSelectedTextInOppositeDirectionOnFirstLine.emplace(node.releaseNonNull(), box->minimumCaretOffset());
                else
                    firstPositionForSelectedTextInOppositeDirectionOnFirstLine = makeBoundaryPointBeforeNode(node.releaseNonNull());
            }
        }

        if (firstLineOnlyContainsSelectedTextInOppositeDirection)
            adjustedStart = WTF::move(firstPositionForSelectedTextInOppositeDirectionOnFirstLine);

        bool lastLineOnlyContainsSelectedTextInOppositeDirection = true;
        lastLineDirection = primaryDirection(end);
        std::optional<BoundaryPoint> lastPositionForSelectedTextInOppositeDirectionOnLastLine;
        for (auto box = renderedEnd.box(); box; box = advanceInDirection(box, lastLineDirection, BoxIterationDirection::OppositeOfLine)) {
            targetBidiLevelAtEnd = std::min(targetBidiLevelAtEnd, box->bidiLevel());

            if (box->direction() == lastLineDirection)
                lastLineOnlyContainsSelectedTextInOppositeDirection = false;

            if (!lastLineOnlyContainsSelectedTextInOppositeDirection)
                continue;

            if (RefPtr node = box->renderer().node()) {
                if (box->isText())
                    lastPositionForSelectedTextInOppositeDirectionOnLastLine.emplace(node.releaseNonNull(), box->maximumCaretOffset());
                else
                    lastPositionForSelectedTextInOppositeDirectionOnLastLine = makeBoundaryPointAfterNode(node.releaseNonNull());
            }
        }

        if (lastLineOnlyContainsSelectedTextInOppositeDirection)
            adjustedEnd = WTF::move(lastPositionForSelectedTextInOppositeDirectionOnLastLine);
    }

    if (!adjustedStart && bidiLevelAtStart > targetBidiLevelAtStart && start != logicalStartOfLine(start) && endpoints.contains(RangeEndpointsToAdjust::Start))
        adjustedStart = findBidiBoundary(renderedStart, targetBidiLevelAtStart + 1, movement, firstLineDirection);

    if (!adjustedEnd && bidiLevelAtEnd > targetBidiLevelAtEnd && end != logicalEndOfLine(end) && endpoints.contains(RangeEndpointsToAdjust::End))
        adjustedEnd = findBidiBoundary(renderedEnd, targetBidiLevelAtEnd + 1, movement, lastLineDirection);

    if (!adjustedStart && !adjustedEnd)
        return std::nullopt;

    auto adjustedRange = range;
    if (adjustedStart)
        adjustedRange.start = WTF::move(*adjustedStart);

    if (adjustedEnd)
        adjustedRange.end = WTF::move(*adjustedEnd);

    if (!is_lt(treeOrder(adjustedRange.start, adjustedRange.end)))
        return std::nullopt;

    return adjustedRange;
}

SimpleRange adjustToVisuallyContiguousRange(const SimpleRange& range)
{
    return makeVisuallyContiguousIfNeeded(range, {
        RangeEndpointsToAdjust::Start,
        RangeEndpointsToAdjust::End
    }, SelectionExtentMovement::Closest).value_or(range);
}

EnclosingLayerInfomation computeEnclosingLayer(const SimpleRange& range)
{
    auto [start, end] = positionsForRange(range);

    if (start.isOrphan() || end.isOrphan())
        return { };

    if (!isEditablePosition(start) && range.collapsed())
        return { };

    auto findEnclosingLayer = [](const Position& position) -> RenderLayer* {
        auto* container = position.containerNode();
        if (!container)
            return nullptr;

        auto* renderer = container->renderer();
        if (!renderer)
            return nullptr;

        return renderer->enclosingLayer();
    };

    auto [startLayer, endLayer] = [&] -> std::pair<CheckedPtr<RenderLayer>, CheckedPtr<RenderLayer>> {
        if (RefPtr container = start.containerNode(); container && ImageOverlay::isInsideOverlay(*container)) {
            RefPtr host = container->shadowHost();
            if (!host) {
                ASSERT_NOT_REACHED();
                return { };
            }

            CheckedPtr renderer = host->renderer();
            if (!renderer)
                return { };

            CheckedPtr enclosingLayer = renderer->enclosingLayer();
            return { enclosingLayer, enclosingLayer };
        }

        return { findEnclosingLayer(start), findEnclosingLayer(end) };
    }();

    if (!startLayer)
        return { };

    if (!endLayer)
        return { };

    for (CheckedPtr layer = startLayer->commonAncestorWithLayer(*endLayer); layer; layer = layer->enclosingContainingBlockLayer(CrossFrameBoundaries::Yes)) {
        if (!layer->isComposited())
            continue;

        RefPtr graphicsLayer = [layer] -> RefPtr<GraphicsLayer> {
            auto* backing = layer->backing();
            if (auto* scrolledContentsLayer = backing->scrolledContentsLayer())
                return scrolledContentsLayer;

            if (auto* foregroundLayer = backing->foregroundLayer())
                return foregroundLayer;

            if (backing->isFrameLayerWithTiledBacking())
                return backing->parentForSublayers();

            return backing->graphicsLayer();
        }();

        if (!graphicsLayer)
            continue;

        auto identifier = graphicsLayer->layerIDIgnoringStructuralLayer();
        if (!identifier)
            continue;

        return { WTF::move(startLayer), WTF::move(endLayer), WTF::move(layer), WTF::move(graphicsLayer), WTF::move(identifier) };
    }
    return { };
}

void adjustVisibleExtentPreservingVisualContiguity(const VisiblePosition& base, VisiblePosition& extent, SelectionExtentMovement movement)
{
    auto start = makeBoundaryPoint(base.deepEquivalent());
    auto end = makeBoundaryPoint(extent.deepEquivalent());
    if (!start || !end)
        return;

    OptionSet<RangeEndpointsToAdjust> endpoints;
    auto baseExtentOrder = treeOrder<ComposedTree>(*start, *end);
    bool startIsMoving = is_gt(baseExtentOrder);
    bool endIsMoving = is_lt(baseExtentOrder);
    if (startIsMoving) {
        std::swap(start, end);
        endpoints.add(RangeEndpointsToAdjust::Start);
    } else if (endIsMoving)
        endpoints.add(RangeEndpointsToAdjust::End);
    else
        return;

    auto adjustedRange = makeVisuallyContiguousIfNeeded({ WTF::move(*start), WTF::move(*end) }, endpoints, movement);
    if (!adjustedRange)
        return;

    extent = { makeContainerOffsetPosition(startIsMoving ? adjustedRange->start : adjustedRange->end) };
}

bool crossesBidiTextBoundaryInSameLine(const VisiblePosition& position, const VisiblePosition& other)
{
    if (!inSameLine(position, other))
        return false;

    std::optional<unsigned char> currentLevel;
    bool foundDifferentBidiLevel = false;
    forEachRenderedBoxBetween(RenderedPosition { position }, RenderedPosition { other }, [&](auto box) {
        auto bidiLevel = box->bidiLevel();
        if (!currentLevel) {
            currentLevel = bidiLevel;
            return IterationStatus::Continue;
        }

        if (currentLevel == bidiLevel)
            return IterationStatus::Continue;

        foundDifferentBidiLevel = true;
        return IterationStatus::Done;
    });

    return foundDifferentBidiLevel;
}

// Determines whether a node is inside a range or visibly starts and ends at the boundaries of the range.
// Call this function to determine whether a node is visibly fit inside selectedRange
bool isNodeVisiblyContainedWithin(Node& node, const SimpleRange& range)
{
    if (contains<ComposedTree>(range, node))
        return true;

    auto startPosition = makeDeprecatedLegacyPosition(range.start);
    auto endPosition = makeDeprecatedLegacyPosition(range.end);

    bool startIsVisuallySame = visiblePositionBeforeNode(node) == startPosition;
    if (startIsVisuallySame && positionInParentAfterNode(node) < endPosition)
        return true;

    bool endIsVisuallySame = visiblePositionAfterNode(node) == endPosition;
    if (endIsVisuallySame && startPosition < positionInParentBeforeNode(node))
        return true;

    return startIsVisuallySame && endIsVisuallySame;
}

bool canMergeLists(Element* firstList, Element* secondList)
{
    auto* first = dynamicDowncast<HTMLElement>(firstList);
    auto* second = dynamicDowncast<HTMLElement>(secondList);
    if (!first || !second)
        return false;

    return first->localName() == second->localName() // make sure the list types match (ol vs. ul)
        && first->hasEditableStyle() && second->hasEditableStyle() // both lists are editable
        && first->rootEditableElement() == second->rootEditableElement() // don't cross editing boundaries
        // Make sure there is no visible content between this li and the previous list.
        && isVisiblyAdjacent(positionInParentAfterNode(*first), positionInParentBeforeNode(*second));
}

Position firstEditablePositionAfterPositionInRoot(const Position& position, ContainerNode* highestRoot)
{
    if (!highestRoot)
        return { };

    // position falls before highestRoot.
    if (auto result = firstPositionInNode(*highestRoot); position < result && highestRoot->hasEditableStyle())
        return result;

    Position candidate = position;

    if (&position.deprecatedNode()->treeScope() != &highestRoot->treeScope()) {
        RefPtr shadowAncestor = highestRoot->treeScope().ancestorNodeInThisScope(position.deprecatedNode());
        if (!shadowAncestor)
            return { };

        candidate = positionAfterNode(*shadowAncestor);
    }

    while (candidate.deprecatedNode() && !isEditablePosition(candidate) && candidate.deprecatedNode()->isDescendantOf(*highestRoot))
        candidate = isAtomicNode(protect(candidate.deprecatedNode())) ? positionInParentAfterNode(protect(*candidate.deprecatedNode())) : nextVisuallyDistinctCandidate(candidate);

    if (candidate.deprecatedNode() && !candidate.deprecatedNode()->isInclusiveDescendantOf(*highestRoot))
        return { };

    return candidate;
}

Position lastEditablePositionBeforePositionInRoot(const Position& position, ContainerNode* highestRoot)
{
    if (!highestRoot)
        return { };

    // When position falls after highestRoot, the result is easy to compute.
    if (auto result = lastPositionInNode(*highestRoot); position > result)
        return result;

    Position candidate = position;

    if (&position.deprecatedNode()->treeScope() != &highestRoot->treeScope()) {
        RefPtr shadowAncestor = highestRoot->treeScope().ancestorNodeInThisScope(position.deprecatedNode());
        if (!shadowAncestor)
            return { };

        candidate = firstPositionInOrBeforeNode(shadowAncestor.get());
    }

    while (candidate.deprecatedNode() && !isEditablePosition(candidate) && candidate.deprecatedNode()->isDescendantOf(*highestRoot))
        candidate = isAtomicNode(protect(candidate.deprecatedNode())) ? positionInParentBeforeNode(protect(*candidate.deprecatedNode())) : previousVisuallyDistinctCandidate(candidate);

    if (candidate.deprecatedNode() && !candidate.deprecatedNode()->isInclusiveDescendantOf(*highestRoot))
        return { };
    
    return candidate;
}

} // namespace WebCore
