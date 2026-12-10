/*
 * Copyright (C) 2004-2025 Apple Inc. All rights reserved.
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
#include "VisibleSelectionLayout.h"

#include "BoundaryPointInlines.h"
#include "Document.h"
#include "Editing.h"
#include "EditingLayout.h"
#include "ElementInlines.h"
#include "HTMLInputElement.h"
#include "PositionInlines.h"
#include "PositionLayout.h"
#include "Settings.h"
#include "ShadowRoot.h"
#include "TextIterator.h"
#include "TreeScopeInlines.h"
#include "VisibleUnits.h"
#include <stdio.h>
#include <wtf/Assertions.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/text/CString.h>
#include <wtf/text/MakeString.h>
#include <wtf/text/StringBuilder.h>
#include <wtf/text/TextStream.h>
#include <wtf/unicode/CharacterNames.h>

namespace WebCore {

bool VisibleSelectionLayout::isAll(const VisibleSelection& self, EditingBoundaryCrossingRule rule)
{
    return !self.nonBoundaryShadowTreeRootNode() && visibleStartOf(self).previous(rule).isNull() && visibleEndOf(self).next(rule).isNull();
}

void VisibleSelectionLayout::appendTrailingWhitespace(VisibleSelection& self)
{
    RefPtr scope = deprecatedEnclosingBlockFlowElement(protect(self.m_end.deprecatedNode()).get());
    if (!scope)
        return;

    CharacterIterator charIt(*makeSimpleRange(self.m_end, makeBoundaryPointAfterNodeContents(*scope)), TextIteratorBehavior::EmitsCharactersBetweenAllVisiblePositions);
    for (; !charIt.atEnd() && charIt.text().length(); charIt.advance(1)) {
        char16_t c = charIt.text()[0];
        if ((!deprecatedIsSpaceOrNewline(c) && c != noBreakSpace) || c == '\n')
            break;
        self.m_end = makeDeprecatedLegacyPosition(charIt.range().end);
        if (self.m_anchorIsFirst)
            self.m_focus = self.m_end;
        else
            self.m_anchor = self.m_end;
    }
}

void VisibleSelectionLayout::setBaseAndExtentToDeepEquivalents(VisibleSelection& self)
{
    // If only one of anchor and focus is null, convert to a caret selection.
    // FIXME: Seems like a better rule would be to convert to no selection.
    if (self.m_anchor.isNull())
        self.m_anchor = self.m_focus;
    if (self.m_focus.isNull())
        self.m_focus = self.m_anchor;

    self.m_anchorIsFirst = is_lteq(treeOrder<ShadowIncludingTree>(self.m_anchor, self.m_focus));

    self.m_base = VisiblePosition(self.m_anchor, self.m_affinity).deepEquivalent();
    if (self.m_anchor == self.m_focus)
        self.m_extent = self.m_base;
    else
        self.m_extent = VisiblePosition(self.m_focus, self.m_affinity).deepEquivalent();
    if (self.m_base.isNull() != self.m_extent.isNull()) {
        if (self.m_base.isNull())
            self.m_base = self.m_extent;
        else
            self.m_extent = self.m_base;
    }
}

void VisibleSelectionLayout::adjustSelectionRespectingGranularity(VisibleSelection& self, TextGranularity granularity)
{
    switch (granularity) {
        case TextGranularity::CharacterGranularity:
            // Don't do any expansion.
            break;
        case TextGranularity::WordGranularity: {
            // General case: Select the word the caret is positioned inside of, or at the start of (RightWordIfOnBoundary).
            // Edge case: If the caret is after the last word in a soft-wrapped line or the last word in
            // the document, select that last word (LeftWordIfOnBoundary).
            // Edge case: If the caret is after the last word in a paragraph, select from the end of the
            // last word to the line break (also RightWordIfOnBoundary);
            VisiblePosition start = VisiblePosition(self.m_start, self.m_affinity);
            VisiblePosition originalEnd(self.m_end, self.m_affinity);
            WordSide side = WordSide::RightWordIfOnBoundary;
            if (isEndOfEditableOrNonEditableContent(start) || (isEndOfLine(start) && !isStartOfLine(start) && !isEndOfParagraph(start)))
                side = WordSide::LeftWordIfOnBoundary;
            self.m_start = startOfWord(start, side).deepEquivalent();
            side = WordSide::RightWordIfOnBoundary;
            if (isEndOfEditableOrNonEditableContent(originalEnd) || (isEndOfLine(originalEnd) && !isStartOfLine(originalEnd) && !isEndOfParagraph(originalEnd)))
                side = WordSide::LeftWordIfOnBoundary;

            VisiblePosition wordEnd(endOfWord(originalEnd, side));
            VisiblePosition end(wordEnd);
            
            if (isEndOfParagraph(originalEnd) && !isEmptyTableCell(protect(self.m_start.deprecatedNode()).get())) {
                // Select the paragraph break (the space from the end of a paragraph to the start of 
                // the next one) to match TextEdit.
                end = wordEnd.next();
                
                if (RefPtr table = isFirstPositionAfterTable(end)) {
                    // The paragraph break after the last paragraph in the last cell of a block table ends
                    // at the start of the paragraph after the table.
                    if (isBlock(*table))
                        end = end.next(CannotCrossEditingBoundary);
                    else
                        end = wordEnd;
                }
                
                if (end.isNull())
                    end = wordEnd;
                    
            }
                
            self.m_end = end.deepEquivalent();

            // End must not be before start.
            if (self.m_start.deprecatedNode() == self.m_end.deprecatedNode() && self.m_start.deprecatedEditingOffset() > self.m_end.deprecatedEditingOffset())
                std::swap(self.m_start, self.m_end);
            break;
        }
        case TextGranularity::SentenceGranularity:
            self.m_start = startOfSentence(VisiblePosition(self.m_start, self.m_affinity)).deepEquivalent();
            self.m_end = endOfSentence(VisiblePosition(self.m_end, self.m_affinity)).deepEquivalent();
            break;
        case TextGranularity::LineGranularity: {
            self.m_start = startOfLine(VisiblePosition(self.m_start, self.m_affinity)).deepEquivalent();
            VisiblePosition end = endOfLine(VisiblePosition(self.m_end, self.m_affinity));
            // If the end of this line is at the end of a paragraph, include the space 
            // after the end of the line in the selection.
            if (isEndOfParagraph(end)) {
                VisiblePosition next = end.next();
                if (next.isNotNull())
                    end = next;
            }
            self.m_end = end.deepEquivalent();
            break;
        }
        case TextGranularity::LineBoundary:
            self.m_start = startOfLine(VisiblePosition(self.m_start, self.m_affinity)).deepEquivalent();
            self.m_end = endOfLine(VisiblePosition(self.m_end, self.m_affinity)).deepEquivalent();
            break;
        case TextGranularity::ParagraphGranularity: {
            VisiblePosition position(self.m_start, self.m_affinity);
            if (isStartOfLine(position) && isEndOfEditableOrNonEditableContent(position))
                position = position.previous();
            self.m_start = startOfParagraph(position).deepEquivalent();
            VisiblePosition visibleParagraphEnd = endOfParagraph(VisiblePosition(self.m_end, self.m_affinity));
            
            // Include the "paragraph break" (the space from the end of this paragraph to the start
            // of the next one) in the selection.
            VisiblePosition end(visibleParagraphEnd.next());

            if (RefPtr table = isFirstPositionAfterTable(end)) {
                // The paragraph break after the last paragraph in the last cell of a block table ends
                // at the start of the paragraph after the table, not at the position just after the table.
                if (isBlock(*table))
                    end = end.next(CannotCrossEditingBoundary);
                // There is no parargraph break after the last paragraph in the last cell of an inline table.
                else
                    end = visibleParagraphEnd;
            }

            if (end.isNull())
                end = visibleParagraphEnd;

            self.m_end = end.deepEquivalent();
            break;
        }
        case TextGranularity::DocumentBoundary:
            self.m_start = startOfDocument(protect(self.m_start.document())).deepEquivalent();
            self.m_end = endOfDocument(protect(self.m_end.document())).deepEquivalent();
            break;
        case TextGranularity::ParagraphBoundary:
            self.m_start = startOfParagraph(VisiblePosition(self.m_start, self.m_affinity)).deepEquivalent();
            self.m_end = endOfParagraph(VisiblePosition(self.m_end, self.m_affinity)).deepEquivalent();
            break;
        case TextGranularity::SentenceBoundary:
            self.m_start = startOfSentence(VisiblePosition(self.m_start, self.m_affinity)).deepEquivalent();
            self.m_end = endOfSentence(VisiblePosition(self.m_end, self.m_affinity)).deepEquivalent();
            break;
        case TextGranularity::DocumentGranularity:
            ASSERT_NOT_REACHED();
            break;
    }
    
    // Make sure we do not have a dangling start or end.
    if (self.m_start.isNull())
        self.m_start = self.m_end;
    if (self.m_end.isNull())
        self.m_end = self.m_start;
}

void VisibleSelectionLayout::updateSelectionType(VisibleSelection& self)
{
    if (self.m_start.isNull()) {
        ASSERT(self.m_end.isNull());
        self.m_type = SelectionType::None;
        self.m_affinity = Affinity::Downstream;
    } else if (self.m_start == self.m_end || upstream(self.m_start) == upstream(self.m_end))
        self.m_type = SelectionType::Caret;
    else {
        self.m_type = SelectionType::Range;
        self.m_affinity = Affinity::Downstream;
    }
}

void VisibleSelectionLayout::validateInLayout(VisibleSelection& self, TextGranularity granularity)
{
    setBaseAndExtentToDeepEquivalents(self);

    self.m_start = self.m_anchorIsFirst ? self.m_base : self.m_extent;
    self.m_end = self.m_anchorIsFirst ? self.m_extent : self.m_base;

    auto startBeforeAdjustments = self.m_start;
    auto endBeforeAdjustments = self.m_end;

    adjustSelectionRespectingGranularity(self, granularity);
    self.adjustSelectionToAvoidCrossingShadowBoundaries();
    adjustSelectionToAvoidCrossingEditingBoundaries(self);
    updateSelectionType(self);

    bool shouldUpdateAnchor = self.m_start != startBeforeAdjustments;
    bool shouldUpdateFocus = self.m_end != endBeforeAdjustments;

    if (self.isRange()) {
        // "Constrain" the selection to be the smallest equivalent range of nodes.
        // This is a somewhat arbitrary choice, but experience shows that it is
        // useful to make to make the selection "canonical" (if only for
        // purposes of comparing selections). This is an ideal point of the code
        // to do this operation, since all selection changes that result in a RANGE
        // come through here before anyone uses it.
        // FIXME: Canonicalizing is good, but haven't we already done it (when we
        // set these two positions to VisiblePosition deepEquivalent()s above)?
        self.m_start = downstream(self.m_start);
        self.m_end = upstream(self.m_end);

        // Position::downstream() or Position::upstream() might violate editing boundaries
        // if an anchor node has a Shadow DOM even though they should not. But because this
        // happens in practice, adjust selection to avoid crossing editing boundaries again.
        // See https://bugs.webkit.org/show_bug.cgi?id=87463.
        adjustSelectionToAvoidCrossingEditingBoundaries(self);
    }

    if (shouldUpdateAnchor) {
        self.m_anchor = self.m_anchorIsFirst ? self.m_start : self.m_end;
        self.m_base = self.m_anchor;
    }
    if (shouldUpdateFocus) {
        self.m_focus = self.m_anchorIsFirst ? self.m_end : self.m_start;
        self.m_extent = self.m_focus;
    }
}

void VisibleSelectionLayout::adjustSelectionToAvoidCrossingEditingBoundaries(VisibleSelection& self)
{
    if (self.m_start.isNull() || self.m_end.isNull())
        return;

    // Early return in the caret case (the state hasn't actually been set yet, so we can't use isCaret()) to avoid the
    // expense of computing highestEditableRoot.
    if (self.m_base == self.m_start && self.m_base == self.m_end)
        return;

    auto baseRoot = highestEditableRoot(self.m_base);
    auto startRoot = highestEditableRoot(self.m_start);
    auto endRoot = highestEditableRoot(self.m_end);
    
    RefPtr baseEditableAncestor = lowestEditableAncestor(protect(self.m_base.containerNode()).get());
    
    // The base, start and end are all in the same region.  No adjustment necessary.
    if (baseRoot == startRoot && baseRoot == endRoot)
        return;
    
    // The selection is based in editable content.
    if (baseRoot) {
        // If the start is outside the base's editable root, cap it at the start of that root.
        // If the start is in non-editable content that is inside the base's editable root, put it
        // at the first editable position after start inside the base's editable root.
        if (startRoot != baseRoot) {
            VisiblePosition first = firstEditablePositionAfterPositionInRoot(self.m_start, baseRoot.get());
            self.m_start = first.deepEquivalent();
            if (self.m_start.isNull()) {
                ASSERT_NOT_REACHED();
                self.m_start = self.m_end;
            }
        }
        // If the end is outside the base's editable root, cap it at the end of that root.
        // If the end is in non-editable content that is inside the base's root, put it
        // at the last editable position before the end inside the base's root.
        if (endRoot != baseRoot) {
            VisiblePosition last = lastEditablePositionBeforePositionInRoot(self.m_end, baseRoot.get());
            self.m_end = last.deepEquivalent();
            if (self.m_end.isNull())
                self.m_end = self.m_start;
        }
    // The selection is based in non-editable content.
    } else {
        // FIXME: Non-editable pieces inside editable content should be atomic, in the same way that editable
        // pieces in non-editable content are atomic.
    
        // The selection ends in editable content or non-editable content inside a different editable ancestor, 
        // move backward until non-editable content inside the same lowest editable ancestor is reached.
        RefPtr endEditableAncestor = lowestEditableAncestor(protect(self.m_end.containerNode()).get());
        if (endRoot || endEditableAncestor != baseEditableAncestor) {
            
            Position p = previousVisuallyDistinctCandidate(self.m_end);
            RefPtr shadowAncestor = endRoot ? endRoot->shadowHost() : nullptr;
            if (p.isNull() && shadowAncestor)
                p = positionAfterNode(*shadowAncestor);
            while (p.isNotNull() && !(lowestEditableAncestor(protect(p.containerNode()).get()) == baseEditableAncestor && !isEditablePosition(p))) {
                RefPtr root = editableRootForPosition(p);
                shadowAncestor = root ? root->shadowHost() : nullptr;
                p = isAtomicNode(protect(p.containerNode())) ? positionInParentBeforeNode(protect(*p.containerNode())) : previousVisuallyDistinctCandidate(p);
                if (p.isNull() && shadowAncestor)
                    p = positionAfterNode(*shadowAncestor);
            }
            VisiblePosition previous(p);

            if (previous.isNull()) {
                self = { };
                return;
            }
            self.m_end = previous.deepEquivalent();
        }

        // The selection starts in editable content or non-editable content inside a different editable ancestor, 
        // move forward until non-editable content inside the same lowest editable ancestor is reached.
        RefPtr startEditableAncestor = lowestEditableAncestor(protect(self.m_start.containerNode()).get());
        if (startRoot || startEditableAncestor != baseEditableAncestor) {
            Position p = nextVisuallyDistinctCandidate(self.m_start);
            RefPtr shadowAncestor = startRoot ? startRoot->shadowHost() : nullptr;
            if (p.isNull() && shadowAncestor)
                p = positionBeforeNode(*shadowAncestor);
            while (p.isNotNull() && !(lowestEditableAncestor(protect(p.containerNode()).get()) == baseEditableAncestor && !isEditablePosition(p))) {
                RefPtr root = editableRootForPosition(p);
                shadowAncestor = root ? root->shadowHost() : nullptr;
                p = isAtomicNode(protect(p.containerNode())) ? positionInParentAfterNode(protect(*p.containerNode())) : nextVisuallyDistinctCandidate(p);
                if (p.isNull() && shadowAncestor)
                    p = positionBeforeNode(*shadowAncestor);
            }
            VisiblePosition next(p);
            
            if (next.isNull()) {
                self = { };
                return;
            }
            self.m_start = next.deepEquivalent();
        }
    }
    
    // Correct the focus if necessary.
    if (baseEditableAncestor != lowestEditableAncestor(protect(self.m_extent.containerNode()).get())) {
        self.m_extent = self.m_anchorIsFirst ? self.m_end : self.m_start;
        self.m_focus = self.m_extent;
    }
}

bool isAll(const VisibleSelection& selection, EditingBoundaryCrossingRule rule)
{
    return VisibleSelectionLayout::isAll(selection, rule);
}

void appendTrailingWhitespace(VisibleSelection& selection)
{
    VisibleSelectionLayout::appendTrailingWhitespace(selection);
}

} // namespace WebCore
