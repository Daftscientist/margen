/*
 * Copyright (C) 2004-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2015-2018 Google Inc. All rights reserved.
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
#include "Position.h"

#include "BoundaryPoint.h"
#include "CSSComputedStyleDeclaration.h"
#include "ContainerNodeInlines.h"
#include "EditingInlines.h"
#include "Editing.h"
#include "EditingLayout.h"
#include "ElementInlines.h"
#include "HTMLBRElement.h"
#include "HTMLBodyElement.h"
#include "HTMLHtmlElement.h"
#include "HTMLNames.h"
#include "HTMLTableElement.h"
#include "InlineIteratorLineBox.h"
#include "InlineIteratorLogicalOrderTraversal.h"
#include "InlineIteratorTextBox.h"
#include "InlineRunAndOffset.h"
#include "Logging.h"
#include "NodeTraversal.h"
#include "PositionIterator.h"
#include "PositionLayout.h"
#include "RenderBlock.h"
#include "RenderBlockFlow.h"
#include "RenderBoxInlines.h"
#include "RenderFlexibleBox.h"
#include "RenderGrid.h"
#include "RenderInline.h"
#include "RenderIterator.h"
#include "RenderLineBreak.h"
#include "RenderObjectInlines.h"
#include "RenderText.h"
#include "RenderTextFragment.h"
#include "SVGElementTypeHelpers.h"
#include "SVGTextElement.h"
#include "Text.h"
#include "TextIterator.h"
#include "VisiblePosition.h"
#include "VisibleUnits.h"
#include <stdio.h>
#include <wtf/StdLibExtras.h>
#include <wtf/text/CString.h>
#include <wtf/text/MakeString.h>
#include <wtf/text/TextStream.h>
#include <wtf/unicode/CharacterNames.h>

#if ENABLE(TREE_DEBUGGING)
#include <wtf/text/StringBuilder.h>
#endif

namespace WebCore {

using namespace HTMLNames;

static bool hasInlineRun(RenderObject& renderer)
{
    if (auto* renderBox = dynamicDowncast<RenderBox>(renderer); renderBox && InlineIterator::boxFor(*renderBox))
        return true;
    if (auto* renderText = dynamicDowncast<RenderText>(renderer); renderText && InlineIterator::lineLeftmostTextBoxFor(*renderText))
        return true;
    if (auto* renderLineBreak = dynamicDowncast<RenderLineBreak>(renderer); renderLineBreak && InlineIterator::boxFor(*renderLineBreak))
        return true;
    return false;
}

static Node* nextRenderedEditable(SUPPRESS_UNCHECKED_LOCAL Node* node)
{
    while ((node = nextLeafNode(protect(node)))) {
        CheckedPtr renderer = node->renderer();
        if (!renderer || !node->hasEditableStyle())
            continue;
        if (hasInlineRun(*renderer))
            return node;
    }
    return nullptr;
}

static Node* previousRenderedEditable(SUPPRESS_UNCHECKED_LOCAL Node* node)
{
    while ((node = previousLeafNode(protect(node)))) {
        CheckedPtr renderer = node->renderer();
        if (!renderer || !node->hasEditableStyle())
            continue;
        if (hasInlineRun(*renderer))
            return node;
    }
    return nullptr;
}

// return first preceding DOM position rendered at a different location, or "this"
Position previousCharacterPosition(const Position& self, Affinity affinity)
{
    if (self.isNull())
        return { };

    RefPtr fromRootEditableElement = protect(self.deprecatedNode())->rootEditableElement();

    bool atStartOfLine = isStartOfLine(VisiblePosition(self, affinity));
    bool rendered = isCandidate(self);
    
    Position currentPosition = self;
    while (!currentPosition.atStartOfTree()) {
        currentPosition = currentPosition.previous();

        if (protect(currentPosition.deprecatedNode())->rootEditableElement() != fromRootEditableElement)
            return self;

        if (atStartOfLine || !rendered) {
            if (isCandidate(currentPosition))
                return currentPosition;
        } else if (rendersInDifferentPosition(self, currentPosition))
            return currentPosition;
    }
    
    return self;
}

// Whether or not [node, 0] and [node, lastOffsetForEditing(node)] are their own VisiblePositions.
// If true, adjacent candidates are visually distinct.
// FIXME: Disregard nodes with renderers that have no height, as we do in isCandidate.
// FIXME: Share code with isCandidate, if possible.
static bool endsOfNodeAreVisuallyDistinctPositions(Node* node)
{
    if (!node || !node->renderer())
        return false;
        
    if (!node->renderer()->isInline())
        return true;
        
    // Don't include inline tables.
    if (is<HTMLTableElement>(*node))
        return false;
    
    if (!node->renderer()->isBlockLevelReplacedOrAtomicInline() || !canHaveChildrenForEditing(*node) || !downcast<RenderBox>(*node->renderer()).borderBoxHeight())
        return false;

    // There is a VisiblePosition inside an empty inline-block container.
    if (!node->hasChildNodes())
        return true;

    return !hasRenderedNonAnonymousDescendantsWithHeight(downcast<RenderElement>(*node->renderer()));
}

static Node* enclosingVisualBoundary(SUPPRESS_UNCHECKED_LOCAL Node* node)
{
    while (node && !endsOfNodeAreVisuallyDistinctPositions(protect(node)))
        node = node->parentNode();

    return node;
}

// The first-letter and remaining text are separate renderers but share one DOM
// text node. upstream/downstream must not cross this boundary, just like they
// must not cross visually distinct node boundaries.
static bool crossesFirstLetterBoundary(const RenderObject& renderer, const PositionIterator& current, const PositionIterator& previousLastVisible)
{
    auto* textFragment = dynamicDowncast<RenderTextFragment>(renderer);
    if (!textFragment || !textFragment->firstLetter())
        return false;
    if (current.node() != previousLastVisible.node())
        return false;
    auto fragmentStart = static_cast<int>(textFragment->start());
    auto currentOffset = current.offsetInLeafNode();
    auto lastOffset = previousLastVisible.offsetInLeafNode();

    bool currentOffsetIsInFirstLetter = currentOffset < fragmentStart;
    bool lastOffsetIsInFirstLetter = lastOffset < fragmentStart;
    return currentOffsetIsInFirstLetter != lastOffsetIsInFirstLetter;
}

// upstream() and downstream() want to return positions that are either in a
// text node or at just before a non-text node.  This method checks for that.
static bool isStreamer(const PositionIterator& pos)
{
    RefPtr node = pos.node();
    if (!node)
        return true;

    if (isAtomicNode(node.get()))
        return true;

    return pos.atStartOfNode();
}

// This function and downstream() are used for moving back and forth between visually equivalent candidates.
// For example, for the text node "foo     bar" where whitespace is collapsible, there are two candidates 
// that map to the VisiblePosition between 'b' and the space.  This function will return the left candidate 
// and downstream() will return the right one.
// Also, upstream() will return [boundary, 0] for any of the positions from [boundary, 0] to the first candidate
// in boundary, where endsOfNodeAreVisuallyDistinctPositions(boundary) is true.
Position upstream(const Position& self, EditingBoundaryCrossingRule rule)
{
    RefPtr startNode = self.deprecatedNode();
    if (!startNode)
        return { };

    // iterate backward from there, looking for a qualified position
    RefPtr boundary = enclosingVisualBoundary(startNode.get());
    // FIXME: PositionIterator should respect Before and After positions.
    RefPtr anchorNode = self.anchorNode();
    PositionIterator lastVisible = self.anchorType() == Position::PositionIsAfterAnchor ? makeDeprecatedLegacyPosition(anchorNode.get(), caretMaxOffset(*anchorNode)) : self;
    PositionIterator currentPosition = lastVisible;
    bool startEditable = startNode->hasEditableStyle();
    RefPtr lastNode = startNode;
    bool boundaryCrossed = false;
    for (; !currentPosition.atStart(); currentPosition.decrement()) {
        Ref currentNode = *currentPosition.node();
        
        // Don't check for an editability change if we haven't moved to a different node,
        // to avoid the expense of computing hasEditableStyle().
        if (currentNode.ptr() != lastNode) {
            // Don't change editability.
            bool currentEditable = currentNode->hasEditableStyle();
            if (startEditable != currentEditable) {
                if (rule == CannotCrossEditingBoundary)
                    break;
                boundaryCrossed = true;
            }
            lastNode = currentNode.ptr();
        }

        // There is no caret position in non-text svg elements.
        if (currentNode->isSVGElement() && !is<SVGTextElement>(currentNode))
            continue;

        // If we've moved to a position that is visually distinct, return the last saved position. There 
        // is code below that terminates early if we're *about* to move to a visually distinct position.
        if (endsOfNodeAreVisuallyDistinctPositions(currentNode.ptr()) && currentNode.ptr() != boundary)
            return lastVisible;

        // skip position in unrendered or invisible node
        CheckedPtr renderer = currentNode->renderer();
        if (!renderer || renderer->style().visibility() != Visibility::Visible)
            continue;

        if (rule == CanCrossEditingBoundary && boundaryCrossed) {
            lastVisible = currentPosition;
            break;
        }

        if (crossesFirstLetterBoundary(*renderer, currentPosition, lastVisible))
            return lastVisible;

        // track last visible streamer position
        if (isStreamer(currentPosition))
            lastVisible = currentPosition;
        
        // Don't move past a position that is visually distinct.  We could rely on code above to terminate and 
        // return lastVisible on the next iteration, but we terminate early to avoid doing a computeNodeIndex() call.
        if (endsOfNodeAreVisuallyDistinctPositions(currentNode.ptr()) && currentPosition.atStartOfNode())
            return lastVisible;

        // Return position after tables and nodes which have content that can be ignored.
        if (editingIgnoresContent(currentNode) || isRenderedTable(currentNode.ptr())) {
            if (currentPosition.atEndOfNode())
                return positionAfterNode(currentNode);
            continue;
        }

        // return current position if it is in rendered text
        if (CheckedPtr textRenderer = dynamicDowncast<RenderText>(*renderer)) {
            auto [firstTextBox, orderCache] = InlineIterator::firstTextBoxInLogicalOrderFor(*textRenderer);
            if (!firstTextBox)
                continue;

            if (currentNode.ptr() != startNode) {
                // This assertion fires in layout tests in the case-transform.html test because
                // of a mix-up between offsets in the text in the DOM tree with text in the
                // render tree which can have a different length due to case transformation.
                // Until we resolve that, disable this so we can run the layout tests!
                //ASSERT(currentOffset >= renderer->caretMaxOffset());
                return makeDeprecatedLegacyPosition(currentNode.ptr(), caretMaxOffset(currentNode));
            }

            auto textOffset = convertNodeOffsetToOffsetInTextFragment(*textRenderer, currentPosition.offsetInLeafNode());
            for (auto box = firstTextBox; box;) {
                if (textOffset > box->start() && textOffset <= box->end())
                    return currentPosition;

                auto nextBox = InlineIterator::nextTextBoxInLogicalOrder(box, orderCache);
                if (textOffset == box->end() + 1 && nextBox && box->lineBox() != nextBox->lineBox())
                    return currentPosition;

                box = nextBox;
            }
        }
    }

    return lastVisible;
}

// This function and upstream() are used for moving back and forth between visually equivalent candidates.
// For example, for the text node "foo     bar" where whitespace is collapsible, there are two candidates 
// that map to the VisiblePosition between 'b' and the space.  This function will return the right candidate 
// and upstream() will return the left one.
// Also, downstream() will return the last position in the last atomic node in boundary for all of the positions
// in boundary after the last candidate, where endsOfNodeAreVisuallyDistinctPositions(boundary).
// FIXME: This function should never be called when the line box tree is dirty. See https://bugs.webkit.org/show_bug.cgi?id=97264
Position downstream(const Position& self, EditingBoundaryCrossingRule rule)
{
    RefPtr startNode = self.deprecatedNode();
    if (!startNode)
        return { };

    // iterate forward from there, looking for a qualified position
    RefPtr boundary = enclosingVisualBoundary(startNode.get());
    // FIXME: PositionIterator should respect Before and After positions.
    RefPtr anchorNode = self.anchorNode();
    PositionIterator lastVisible = self.anchorType() == Position::PositionIsAfterAnchor ? makeDeprecatedLegacyPosition(anchorNode.get(), caretMaxOffset(*anchorNode)) : self;
    PositionIterator currentPosition = lastVisible;
    bool startEditable = startNode->hasEditableStyle();
    auto lastNode = startNode;
    bool boundaryCrossed = false;
    for (; !currentPosition.atEnd(); currentPosition.increment()) {
        Ref currentNode = *currentPosition.node();

        // Don't check for an editability change if we haven't moved to a different node,
        // to avoid the expense of computing hasEditableStyle().
        if (currentNode.ptr() != lastNode.get()) {
            // Don't change editability.
            bool currentEditable = currentNode->hasEditableStyle();
            if (startEditable != currentEditable) {
                if (rule == CannotCrossEditingBoundary)
                    break;
                boundaryCrossed = true;
            }

            lastNode = currentNode.ptr();
        }

        // stop before going above the body, up into the head
        // return the last visible streamer position
        if (is<HTMLBodyElement>(currentNode.get()) && currentPosition.atEndOfNode())
            break;

        // There is no caret position in non-text svg elements.
        if (currentNode->isSVGElement() && !is<SVGTextElement>(currentNode.get()))
            continue;

        // Do not move to a visually distinct position.
        if (endsOfNodeAreVisuallyDistinctPositions(currentNode.ptr()) && currentNode.ptr() != boundary)
            return lastVisible;
        // Do not move past a visually disinct position.
        // Note: The first position after the last in a node whose ends are visually distinct
        // positions will be [boundary->parentNode(), originalBlock->computeNodeIndex() + 1].
        if (boundary && boundary->parentNode() == currentNode.ptr())
            return lastVisible;

        // skip position in unrendered or invisible node
        CheckedPtr renderer = currentNode->renderer();
        if (!renderer || renderer->style().visibility() != Visibility::Visible)
            continue;

        if (rule == CanCrossEditingBoundary && boundaryCrossed) {
            lastVisible = currentPosition;
            break;
        }

        if (crossesFirstLetterBoundary(*renderer, currentPosition, lastVisible))
            return lastVisible;

        // track last visible streamer position
        if (isStreamer(currentPosition))
            lastVisible = currentPosition;

        // Return position before tables and nodes which have content that can be ignored.
        if (editingIgnoresContent(currentNode) || isRenderedTable(currentNode.ptr())) {
            if (currentPosition.atStartOfNode())
                return positionBeforeNode(currentNode);
            continue;
        }

        // return current position if it is in rendered text
        if (CheckedPtr textRenderer = dynamicDowncast<RenderText>(*renderer)) {
            auto [firstTextBox, orderCache] = InlineIterator::firstTextBoxInLogicalOrderFor(*textRenderer);
            if (!firstTextBox)
                continue;

            if (currentNode.ptr() != startNode) {
                ASSERT(currentPosition.atStartOfNode());
                return makeContainerOffsetPosition(currentNode.ptr(), textRenderer->caretMinOffset());
            }

            auto textOffset = convertNodeOffsetToOffsetInTextFragment(*textRenderer, currentPosition.offsetInLeafNode());
            for (auto box = firstTextBox; box;) {
                if (!box->length() && textOffset == box->start())
                    return currentPosition;

                if (textOffset >= box->start() && textOffset < box->end())
                    return currentPosition;

                auto nextBox = InlineIterator::nextTextBoxInLogicalOrder(box, orderCache);
                if (textOffset == box->end() && nextBox && box->lineBox() != nextBox->lineBox())
                    return currentPosition;

                box = nextBox;
            }
        }
    }

    return lastVisible;
}

bool hasRenderedNonAnonymousDescendantsWithHeight(const RenderElement& renderer)
{
    auto isHorizontal = renderer.isHorizontalWritingMode();
    CheckedPtr stop = renderer.nextInPreOrderAfterChildren();
    for (CheckedPtr descendant = renderer.firstChild(); descendant && descendant != stop; descendant = descendant->nextInPreOrder()) {
        auto shouldSkip = [&] {
            if (descendant->nonPseudoNode())
                return false;
            CheckedPtr renderElement = dynamicDowncast<RenderElement>(*descendant);
            return !renderElement || !renderElement->isFirstLetter();
        };
        if (shouldSkip())
            continue;

        auto boundingBoxLogicalHeight = [&](auto rect) {
            return isHorizontal ? rect.height() : rect.width();
        };

        if (CheckedPtr renderText = dynamicDowncast<RenderText>(*descendant)) {
            if (boundingBoxLogicalHeight(renderText->linesBoundingBox()))
                return true;
            continue;
        }
        if (CheckedPtr renderLineBreak = dynamicDowncast<RenderLineBreak>(*descendant)) {
            if (boundingBoxLogicalHeight(renderLineBreak->linesBoundingBox()))
                return true;
            continue;
        }
        if (CheckedPtr renderInline = dynamicDowncast<RenderInline>(*descendant)) {
            if ((renderInline->isFirstLetter() || isEmptyInline(*renderInline)) && boundingBoxLogicalHeight(renderInline->linesBoundingBox()))
                return true;
            continue;
        }
        if (auto* renderBox = dynamicDowncast<RenderBox>(*descendant)) {
            if (roundToInt(renderBox->logicalHeight()))
                return true;
            continue;
        }
    }
    return false;
}

// This function should be kept in sync with PositionIterator::isCandidate().
bool isCandidate(const Position& self, AllowUserSelectNone allowUserSelectNone)
{
    if (self.isNull())
        return false;

    RefPtr node = self.deprecatedNode();
    CheckedPtr renderer = node->renderer();
    if (!renderer)
        return false;

    if (renderer->style().visibility() != Visibility::Visible)
        return false;

    if (renderer->isBR()) {
        // FIXME: The condition should be m_anchorType == Position::PositionIsBeforeAnchor, but for now we still need to support legacy positions.
        return !self.rawOffset() && self.anchorType() != Position::PositionIsAfterAnchor && !Position::nodeIsUserSelectNone(node->parentNode());
    }

    if (is<RenderText>(*renderer)) {
        auto [resolvedText, resolvedOffset] = resolvedTextRendererAndOffset(self);
        return (allowUserSelectNone == AllowUserSelectNone::Yes || !Position::nodeIsUserSelectNone(node.get())) && resolvedText && resolvedText->containsCaretOffset(resolvedOffset);
    }

    if (positionBeforeOrAfterNodeIsCandidate(*node)) {
        return ((self.atFirstEditingPositionForNode() && self.anchorType() == Position::PositionIsBeforeAnchor)
            || (self.atLastEditingPositionForNode() && self.anchorType() == Position::PositionIsAfterAnchor))
            && (allowUserSelectNone == AllowUserSelectNone::Yes || !Position::nodeIsUserSelectNone(node->parentNode()));
    }

    if (is<HTMLHtmlElement>(*self.anchorNode()))
        return false;

    if (CheckedPtr block = dynamicDowncast<RenderBlock>(*renderer)) {
        if (isAnyOf<RenderBlockFlow, RenderGrid, RenderFlexibleBox>(*block)) {
            if (block->logicalHeight() || is<HTMLBodyElement>(*self.anchorNode()) || protect(self.anchorNode())->isRootEditableElement()) {
                if (!hasRenderedNonAnonymousDescendantsWithHeight(*block))
                    return self.atFirstEditingPositionForNode() && (allowUserSelectNone == AllowUserSelectNone::Yes  || !Position::nodeIsUserSelectNone(node.get()));
                return protect(self.anchorNode())->hasEditableStyle() && (allowUserSelectNone == AllowUserSelectNone::Yes || !Position::nodeIsUserSelectNone(node.get())) && self.atEditingBoundary();
            }
            return false;
        }
    }

    return protect(self.anchorNode())->hasEditableStyle() && (allowUserSelectNone == AllowUserSelectNone::Yes || !Position::nodeIsUserSelectNone(node.get())) && self.atEditingBoundary();
}

bool isRenderedCharacter(const Position& self)
{
    if (!is<Text>(self.deprecatedNode()))
        return false;
    auto [renderText, offset] = resolvedTextRendererAndOffset(self);
    return renderText && renderText->containsRenderedCharacterOffset(offset);
}

static bool inSameEnclosingBlockFlowElement(Node* a, Node* b)
{
    return a && b && deprecatedEnclosingBlockFlowElement(a) == deprecatedEnclosingBlockFlowElement(b);
}

bool rendersInDifferentPosition(const Position& self, const Position& position)
{
    if (self.isNull() || position.isNull())
        return false;

    RefPtr node = self.deprecatedNode();
    CheckedPtr renderer = node->renderer();
    if (!renderer)
        return false;

    RefPtr positionNode = position.deprecatedNode();
    CheckedPtr positionRenderer = positionNode->renderer();
    if (!positionRenderer)
        return false;

    if (renderer->style().visibility() != Visibility::Visible || positionRenderer->style().visibility() != Visibility::Visible)
        return false;

    if (node == positionNode) {
        if (is<HTMLBRElement>(*node))
            return false;

        if (self.rawOffset() == static_cast<unsigned>(position.deprecatedEditingOffset()))
            return false;

        if (!is<Text>(*node))
            return true;
    }

    if (is<HTMLBRElement>(*node) && isCandidate(position))
        return true;

    if (is<HTMLBRElement>(*positionNode) && isCandidate(self))
        return true;

    if (!inSameEnclosingBlockFlowElement(node.get(), positionNode.get()))
        return true;

    auto [textRenderer, thisOffset] = resolvedTextRendererAndOffset(self);
    if (textRenderer && !textRenderer->containsCaretOffset(thisOffset))
        return false;

    auto [textPositionRenderer, positionOffset] = resolvedTextRendererAndOffset(position);
    if (textPositionRenderer && !textPositionRenderer->containsCaretOffset(positionOffset))
        return false;

    unsigned thisRenderedOffset = textRenderer ? textRenderer->countRenderedCharacterOffsetsUntil(thisOffset) : self.rawOffset();
    unsigned positionRenderedOffset = textPositionRenderer ? textPositionRenderer->countRenderedCharacterOffsetsUntil(positionOffset) : position.rawOffset();

    if (renderer == positionRenderer && thisRenderedOffset == positionRenderedOffset)
        return false;

    auto box1 = inlineBoxAndOffset(self, Affinity::Downstream).box;
    auto box2 = inlineBoxAndOffset(position, Affinity::Downstream).box;

    LOG(Editing, "renderer:               %p\n", renderer.get());
    LOG(Editing, "thisRenderedOffset:         %d\n", thisRenderedOffset);
    LOG(Editing, "posRenderer:            %p\n", positionRenderer.get());
    LOG(Editing, "posRenderedOffset:      %d\n", positionRenderedOffset);
    LOG(Editing, "node min/max:           %d:%d\n", caretMinOffset(*node), caretMaxOffset(*node));
    LOG(Editing, "pos node min/max:       %d:%d\n", caretMinOffset(*positionNode), caretMaxOffset(*positionNode));
    LOG(Editing, "----------------------------------------------------------------------\n");

    if (!box1 || !box2)
        return false;

    if (box1->lineBox() != box2->lineBox())
        return true;

    if (nextRenderedEditable(node.get()) == positionNode && thisRenderedOffset == static_cast<unsigned>(caretMaxOffset(*positionNode)) && !positionRenderedOffset)
        return false;
    
    if (previousRenderedEditable(node.get()) == positionNode && !thisRenderedOffset && positionRenderedOffset == static_cast<unsigned>(caretMaxOffset(*positionNode)))
        return false;

    return true;
}

// This assumes that it starts in editable content.
Position leadingWhitespacePosition(const Position& self, Affinity affinity, bool considerNonCollapsibleWhitespace)
{
    ASSERT(isEditablePosition(self));
    if (self.isNull())
        return { };
    
    if (is<HTMLBRElement>(*upstream(self).deprecatedNode()))
        return { };

    Position prev = previousCharacterPosition(self, affinity);
    RefPtr node = self.deprecatedNode();
    RefPtr previousNode = prev.deprecatedNode();
    if (prev != self && inSameEnclosingBlockFlowElement(node.get(), previousNode.get())) {
        if (auto* previousText = dynamicDowncast<Text>(*previousNode)) {
            char16_t c = previousText->data()[prev.deprecatedEditingOffset()];
            if (considerNonCollapsibleWhitespace ? (isASCIIWhitespace(c) || c == noBreakSpace) : deprecatedIsCollapsibleWhitespace(c)) {
                if (isEditablePosition(prev))
                    return prev;
            }
        }
    }

    return { };
}

// This assumes that it starts in editable content.
Position trailingWhitespacePosition(const Position& self, Affinity, bool considerNonCollapsibleWhitespace)
{
    ASSERT(isEditablePosition(self));
    if (self.isNull())
        return { };
    
    VisiblePosition v(self);
    char16_t c = v.characterAfter();
    // The space must not be in another paragraph and it must be editable.
    if (!isEndOfParagraph(v) && v.next(CannotCrossEditingBoundary).isNotNull())
        if (considerNonCollapsibleWhitespace ? (isASCIIWhitespace(c) || c == noBreakSpace) : deprecatedIsCollapsibleWhitespace(c))
            return self;
    
    return { };
}

InlineBoxAndOffset inlineBoxAndOffset(const Position& self, Affinity affinity)
{
    return inlineBoxAndOffset(self, affinity, primaryDirection(self));
}

static bool isNonTextLeafChild(RenderObject& object)
{
    if (auto* renderElement = dynamicDowncast<RenderElement>(object))
        return !renderElement->firstChild();
    return false;
}

static InlineIterator::TextBoxIterator searchAheadForBetterMatch(RenderText& renderer)
{
    CheckedPtr container = renderer.containingBlock();
    CheckedPtr<RenderObject> next = &renderer;
    while ((next = next->nextInPreOrder(container.get()))) {
        if (is<RenderBlock>(next))
            return { };
        if (next->isBR())
            return { };
        if (isNonTextLeafChild(*next))
            return { };
        if (CheckedPtr renderText = dynamicDowncast<RenderText>(*next)) {
            if (auto box = InlineIterator::firstTextBoxInLogicalOrderFor(*renderText).first)
                return box;
        }
    }
    return { };
}

static Position downstreamIgnoringEditingBoundaries(Position position)
{
    Position lastPosition;
    while (position != lastPosition) {
        lastPosition = position;
        position = downstream(position, CanCrossEditingBoundary);
    }
    return position;
}

static Position upstreamIgnoringEditingBoundaries(Position position)
{
    Position lastPosition;
    while (position != lastPosition) {
        lastPosition = position;
        position = upstream(position, CanCrossEditingBoundary);
    }
    return position;
}

std::pair<RenderObject*, unsigned> rendererAndOffset(const Position& self)
{
    RefPtr node = self.anchorNode();
    if (!node)
        return { nullptr, 0 };
    auto* renderer = node->renderer();
    if (!renderer)
        return { nullptr, 0 };
    unsigned offset = self.deprecatedEditingOffset();
    CheckedPtr textFragment = dynamicDowncast<RenderTextFragment>(*renderer);
    if (!textFragment || !textFragment->firstLetter())
        return { renderer, offset };

    if (offset >= textFragment->start() && textFragment->text().length())
        return { renderer, offset - textFragment->start() };

    // It looks like we are on the first letter renderer.
    CheckedPtr firstLetterRenderer = dynamicDowncast<RenderText>(textFragment->firstLetter()->firstChild());
    if (!firstLetterRenderer) {
        ASSERT_NOT_REACHED();
        return { nullptr, 0 };
    }

    // The first-letter text may not start at DOM offset 0 (e.g. collapsed whitespace precedes the first letter).
    auto firstLetterStart = textFragment->start() - firstLetterRenderer->text().length();
    if (offset < firstLetterStart)
        return { nullptr, 0 };
    return { firstLetterRenderer, offset - firstLetterStart };
}

std::pair<RenderText*, unsigned> resolvedTextRendererAndOffset(const Position& self)
{
    auto [renderer, offset] = rendererAndOffset(self);
    if (auto* renderText = dynamicDowncast<RenderText>(renderer))
        return { renderText, offset };
    return { nullptr, 0 };
}

InlineBoxAndOffset inlineBoxAndOffset(const Position& self, Affinity affinity, TextDirection primaryDirection)
{
    auto caretOffset = static_cast<unsigned>(self.deprecatedEditingOffset());

    auto [renderer, resolvedOffset] = rendererAndOffset(self);
    if (!renderer)
        return { { }, caretOffset };
    caretOffset = resolvedOffset;

    InlineIterator::LeafBoxIterator box;

    if (CheckedPtr lineBreakRenderer = dynamicDowncast<RenderLineBreak>(*renderer); lineBreakRenderer && lineBreakRenderer->isBR()) {
        if (!caretOffset)
            box = InlineIterator::boxFor(*lineBreakRenderer);
    } else if (CheckedPtr textRenderer = dynamicDowncast<RenderText>(*renderer)) {
        auto textBox = InlineIterator::lineLeftmostTextBoxFor(*textRenderer);
        InlineIterator::TextBoxIterator candidate;

        for (; textBox; ++textBox) {
            unsigned caretMinOffset = textBox->minimumCaretOffset();
            unsigned caretMaxOffset = textBox->maximumCaretOffset();

            if (caretOffset < caretMinOffset || caretOffset > caretMaxOffset || (caretOffset == caretMaxOffset && textBox->isLineBreak()))
                continue;

            if (caretOffset > caretMinOffset && caretOffset < caretMaxOffset)
                return { textBox, caretOffset };

            if ((caretOffset == caretMaxOffset) ^ (affinity == Affinity::Downstream))
                break;

            if ((caretOffset == caretMinOffset) ^ (affinity == Affinity::Upstream))
                break;

            if (caretOffset == caretMaxOffset) {
                auto nextOnLine = textBox->nextLineRightwardOnLine();
                if (nextOnLine && nextOnLine->isLineBreak())
                    break;
            }

            candidate = textBox;
        }

        if (candidate && !candidate->nextTextBox() && affinity == Affinity::Downstream) {
            textBox = searchAheadForBetterMatch(*textRenderer);
            if (textBox)
                caretOffset = textBox->minimumCaretOffset();
        }

        box = textBox ? textBox : candidate;
    } else {
        RefPtr node = self.deprecatedNode();
        if (canHaveChildrenForEditing(*node)) {
            CheckedPtr renderBlockFlow = dynamicDowncast<RenderBlockFlow>(*renderer);
            if (renderBlockFlow && hasRenderedNonAnonymousDescendantsWithHeight(*renderBlockFlow)) {
                // Try a visually equivalent position with possibly opposite editability. This helps in case |this| is in
                // an editable block but surrounded by non-editable positions. It acts to negate the logic at the beginning
                // of RenderObject::createPositionWithAffinity().
                Position equivalent = downstreamIgnoringEditingBoundaries(self);
                if (equivalent == self) {
                    equivalent = upstreamIgnoringEditingBoundaries(self);
                    // FIXME: Can returning nullptr really be correct here?
                    if (equivalent == self || downstreamIgnoringEditingBoundaries(equivalent) == self)
                        return { { }, caretOffset };
                }

                return inlineBoxAndOffset(equivalent, Affinity::Upstream, primaryDirection);
            }
        }
        if (CheckedPtr renderBox = dynamicDowncast<RenderBox>(*renderer)) {
            box = InlineIterator::boxFor(*renderBox);
            if (box && caretOffset > box->minimumCaretOffset() && caretOffset < box->maximumCaretOffset())
                return { box, caretOffset };
        }
    }

    if (!box)
        return { { }, caretOffset };

    unsigned char level = box->bidiLevel();

    if (box->direction() == primaryDirection) {
        if (caretOffset == box->rightmostCaretOffset()) {
            auto nextBox = box->nextLineRightwardOnLine();
            if (!nextBox || nextBox->bidiLevel() >= level)
                return { box, caretOffset };

            level = nextBox->bidiLevel();

            auto previousRun = box->nextLineLeftwardOnLine();
            for (; previousRun; previousRun.traverseLineLeftwardOnLine()) {
                if (previousRun->bidiLevel() <= level)
                    break;
            }

            if (previousRun && previousRun->bidiLevel() == level) // For example, abc FED 123 ^ CBA
                return { box, caretOffset };

            // For example, abc 123 ^ CBA
            for (; nextBox; nextBox.traverseLineRightwardOnLine()) {
                if (nextBox->bidiLevel() < level)
                    break;
                box = nextBox;
            }
            caretOffset = box->rightmostCaretOffset();
        } else {
            auto previousRun = box->nextLineLeftwardOnLine();
            if (!previousRun || previousRun->bidiLevel() >= level)
                return { box, caretOffset };

            level = previousRun->bidiLevel();

            auto nextBox = box->nextLineRightwardOnLine();
            for (; nextBox; nextBox.traverseLineRightwardOnLine()) {
                if (nextBox->bidiLevel() <= level)
                    break;
            }

            if (nextBox && nextBox->bidiLevel() == level)
                return { box, caretOffset };

            for (; previousRun; previousRun.traverseLineLeftwardOnLine()) {
                if (previousRun->bidiLevel() < level)
                    break;
                box = previousRun;
            }

            caretOffset = box->leftmostCaretOffset();
        }
        return { box, caretOffset };
    }

    if (caretOffset == box->leftmostCaretOffset()) {
        auto previousRun = box->nextLineLeftwardOnLineIgnoringLineBreak();
        if (!previousRun || previousRun->bidiLevel() < level) {
            // Left edge of a secondary box. Set to the right edge of the entire box.
            for (auto nextBox = box->nextLineRightwardOnLineIgnoringLineBreak(); nextBox; nextBox.traverseLineRightwardOnLineIgnoringLineBreak()) {
                if (nextBox->bidiLevel() < level)
                    break;
                box = nextBox;
            }
            caretOffset = box->rightmostCaretOffset();
        } else if (previousRun->bidiLevel() > level) {
            // Right edge of a "tertiary" box. Set to the left edge of that box.
            for (auto tertiaryRun = box->nextLineLeftwardOnLineIgnoringLineBreak(); tertiaryRun; tertiaryRun.traverseLineLeftwardOnLineIgnoringLineBreak()) {
                if (tertiaryRun->bidiLevel() <= level)
                    break;
                box = tertiaryRun;
            }
            caretOffset = box->leftmostCaretOffset();
        }
    } else {
        auto nextBox = box->nextLineRightwardOnLineIgnoringLineBreak();
        if (!nextBox || nextBox->bidiLevel() < level) {
            // Right edge of a secondary box. Set to the left edge of the entire box.
            for (auto previousRun = box->nextLineLeftwardOnLineIgnoringLineBreak(); previousRun; previousRun.traverseLineLeftwardOnLineIgnoringLineBreak()) {
                if (previousRun->bidiLevel() < level)
                    break;
                box = previousRun;
            }
            caretOffset = box->leftmostCaretOffset();
        } else if (nextBox->bidiLevel() > level) {
            // Left edge of a "tertiary" box. Set to the right edge of that box.
            for (auto tertiaryRun = box->nextLineRightwardOnLineIgnoringLineBreak(); tertiaryRun; tertiaryRun.traverseLineRightwardOnLineIgnoringLineBreak()) {
                if (tertiaryRun->bidiLevel() <= level)
                    break;
                box = tertiaryRun;
            }
            caretOffset = box->rightmostCaretOffset();
        }
    }

    return { box, caretOffset };
}

TextDirection primaryDirection(const Position& self)
{
    if (!self.anchorNode() || !self.anchorNode()->renderer())
        return TextDirection::LTR;
    if (auto* blockFlow = lineageOfType<RenderBlockFlow>(*self.anchorNode()->renderer()).first())
        return blockFlow->style().writingMode().bidiDirection();
    return TextDirection::LTR;
}

} // namespace WebCore
