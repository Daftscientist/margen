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
#include "VisibleSelection.h"

#include "BoundaryPointInlines.h"
#include "Document.h"
#include "Editing.h"
#include "EditingLayoutInlines.h"
#include "ElementInlines.h"
#include "HTMLInputElement.h"
#include "PositionInlines.h"
#include "SimpleRange.h"
#include "Settings.h"
#include "ShadowRoot.h"
#include "TreeScopeInlines.h"
#include <stdio.h>
#include <wtf/Assertions.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/text/CString.h>
#include <wtf/text/MakeString.h>
#include <wtf/text/StringBuilder.h>
#include <wtf/text/TextStream.h>
#include <wtf/unicode/CharacterNames.h>

namespace WebCore {

const VisibleSelection& VisibleSelection::emptySelection()
{
    static NeverDestroyed<VisibleSelection> selection;
    return selection.get();
}

VisibleSelection::VisibleSelection() = default;

VisibleSelection::VisibleSelection(const Position& anchor, const Position& focus, Affinity affinity, Directionality directionality)
    : m_anchor(anchor)
    , m_focus(focus)
    , m_affinity(affinity)
    , m_directionality(directionality)
{
    validate();
}

VisibleSelection::VisibleSelection(const Position& position, Affinity affinity, Directionality directionality)
    : VisibleSelection(position, position, affinity, directionality)
{
}

VisibleSelection::VisibleSelection(const VisiblePosition& position, Directionality directionality)
    : VisibleSelection(position.deepEquivalent(), position.affinity(), directionality)
{
    // FIXME: Wasteful that this re-canonicalizes, but risky to change since the VisiblePosition object could be from before a mutation and its position may no longer be canonical.
}

VisibleSelection::VisibleSelection(const VisiblePosition& anchor, const VisiblePosition& focus, Directionality directionality)
    : VisibleSelection(anchor.deepEquivalent(), focus.deepEquivalent(), anchor.affinity(), directionality)
{
    // FIXME: Wasteful that this re-canonicalizes, but risky to change since the VisiblePosition objects could be from before a mutation and their positions may no longer be canonical.
}

VisibleSelection::VisibleSelection(const SimpleRange& range, Affinity affinity, Directionality directionality)
    : VisibleSelection(makeDeprecatedLegacyPosition(range.start), makeDeprecatedLegacyPosition(range.end), affinity, directionality)
{
}

VisibleSelection VisibleSelection::selectionFromContentsOfNode(Node* node)
{
    ASSERT(!editingIgnoresContent(*node));
    // VisibleSelection(VisiblePosition { first }, VisiblePosition { last }): each end canonicalised, the default affinity.
    return VisibleSelection(
        editingLayout().canonicalPosition(firstPositionInNode(*node), AllowUserSelectNone::No),
        editingLayout().canonicalPosition(lastPositionInNode(*node), AllowUserSelectNone::No),
        defaultAffinity);
}

const Position& VisibleSelection::uncanonicalizedStart() const
{
    return m_anchorIsFirst ? m_anchor : m_focus;
}

const Position& VisibleSelection::uncanonicalizedEnd() const
{
    return m_anchorIsFirst ? m_focus : m_anchor;
}

std::optional<SimpleRange> VisibleSelection::range() const
{
    auto start = uncanonicalizedStart();
    auto end = uncanonicalizedEnd();
    if (start.document())
        return makeSimpleRange(start, end);
    return makeSimpleRange(start.parentAnchoredEquivalent(), end.parentAnchoredEquivalent());
}

void VisibleSelection::setBase(const Position& position)
{
    m_anchor = position;
    validate();
}

void VisibleSelection::setBase(const VisiblePosition& visiblePosition)
{
    setBase(visiblePosition.deepEquivalent());
}

void VisibleSelection::setExtent(const Position& position)
{
    m_focus = position;
    validate();
}

void VisibleSelection::setExtent(const VisiblePosition& visiblePosition)
{
    setExtent(visiblePosition.deepEquivalent());
}

bool VisibleSelection::isOrphan() const
{
    if (m_base.isOrphan() || m_extent.isOrphan() || m_start.isOrphan() || m_end.isOrphan())
        return true;
    if (m_anchor.isOrphan())
        return true;
    if (m_focus.isOrphan())
        return true;
    return false;
}

RefPtr<Document> VisibleSelection::document() const
{
    auto* document = m_base.document();
    if (!document) {
        document = m_anchor.document();
        if (!document)
            return nullptr;
    }

    if (m_extent.document() != document || m_start.document() != document || m_end.document() != document)
        return nullptr;

    if (m_anchor.document() != document || m_focus.document() != document)
        return nullptr;

    return document;
}

std::optional<SimpleRange> VisibleSelection::firstRange() const
{
    if (isNoneOrOrphaned())
        return std::nullopt;
    // FIXME: Seems likely we don't need to call parentAnchoredEquivalent here.
    return makeSimpleRange(m_start.parentAnchoredEquivalent(), m_end.parentAnchoredEquivalent());
}

std::optional<SimpleRange> VisibleSelection::toNormalizedRange() const
{
    if (isNoneOrOrphaned())
        return std::nullopt;

    // Make sure we have an updated layout since this function is called
    // in the course of running edit commands which modify the DOM.
    // Failing to call this can result in equivalentXXXPosition calls returning
    // incorrect results.
    protect(m_start.anchorNode()->document())->updateLayout();

    // Check again, because updating layout can clear the selection.
    if (isNoneOrOrphaned())
        return std::nullopt;

    Position s, e;
    if (isCaret()) {
        // If the selection is a caret, move the range start upstream. This helps us match
        // the conventions of text editors tested, which make style determinations based
        // on the character before the caret, if any. 
        s = editingLayout().upstream(m_start, CannotCrossEditingBoundary).parentAnchoredEquivalent();
        e = s;
    } else {
        // If the selection is a range, select the minimum range that encompasses the selection.
        // Again, this is to match the conventions of text editors tested, which make style 
        // determinations based on the first character of the selection. 
        // For instance, this operation helps to make sure that the "X" selected below is the 
        // only thing selected. The range should not be allowed to "leak" out to the end of the 
        // previous text node, or to the beginning of the next text node, each of which has a 
        // different style.
        // 
        // On a treasure map, <b>X</b> marks the spot.
        //                       ^ selected
        //
        ASSERT(isRange());
        s = editingLayout().downstream(m_start, CannotCrossEditingBoundary).parentAnchoredEquivalent();
        e = editingLayout().upstream(m_end, CannotCrossEditingBoundary).parentAnchoredEquivalent();
        // Make sure the start is before the end.
        // The end can wind up before the start if collapsed whitespace is the only thing selected.
        if (s > e)
            std::swap(s, e);
    }

    return makeSimpleRange(s, e);
}

void VisibleSelection::validate(TextGranularity granularity)
{
    editingLayout().validateSelection(*this, granularity);
}

void EditingLayoutQueries::validateSelectionWithoutLayout(VisibleSelection& selection)
{
    if (selection.m_anchor.isNull())
        selection.m_anchor = selection.m_focus;
    if (selection.m_focus.isNull())
        selection.m_focus = selection.m_anchor;
    selection.m_anchorIsFirst = is_lteq(treeOrder<ShadowIncludingTree>(selection.m_anchor, selection.m_focus));
    selection.m_base = selection.m_anchor;
    selection.m_extent = selection.m_focus;
    selection.m_start = selection.m_anchorIsFirst ? selection.m_base : selection.m_extent;
    selection.m_end = selection.m_anchorIsFirst ? selection.m_extent : selection.m_base;
    selection.adjustSelectionToAvoidCrossingShadowBoundaries();
    if (selection.m_start.isNull()) {
        selection.m_type = SelectionType::None;
        selection.m_affinity = Affinity::Downstream;
    } else if (selection.m_start == selection.m_end)
        selection.m_type = SelectionType::Caret;
    else {
        selection.m_type = SelectionType::Range;
        selection.m_affinity = Affinity::Downstream;
    }
}

bool VisibleSelection::expandUsingGranularity(TextGranularity granularity)
{
    if (isNone())
        return false;

    validate(granularity);
    return true;
}

// Because we use VisibleSelection to store values in editing commands for use when
// undoing the command, we need to be able to create a selection that, while currently
// invalid, will be valid once the changes are undone. This is a design problem.
// The best fix is likely to get rid of canonicalization from VisibleSelection entirely,
// and then remove this function.
void VisibleSelection::setWithoutValidation(const Position& anchor, const Position& focus)
{
    ASSERT(anchor.isNull() == focus.isNull());
    ASSERT(m_affinity == Affinity::Downstream);
    m_anchor = anchor;
    m_focus = focus;
    m_anchorIsFirst = is_lteq(treeOrder<ShadowIncludingTree>(m_anchor, m_focus));
    m_base = anchor;
    m_extent = focus;
    m_start = m_anchorIsFirst ? anchor : focus;
    m_end = m_anchorIsFirst ? focus : anchor;
    m_type = anchor == focus ? SelectionType::Caret : SelectionType::Range;
}

Position VisibleSelection::adjustPositionForEnd(const Position& currentPosition, Node* startContainerNode)
{
    Ref treeScope = startContainerNode->treeScope();

    ASSERT(&currentPosition.containerNode()->treeScope() != treeScope.ptr());

    if (RefPtr ancestor = treeScope->ancestorNodeInThisScope(currentPosition.containerNode())) {
        if (ancestor->contains(startContainerNode))
            return positionAfterNode(*ancestor);
        return positionBeforeNode(*ancestor);
    }

    if (RefPtr lastChild = treeScope->rootNode().lastChild())
        return positionAfterNode(*lastChild);

    return Position();
}

Position VisibleSelection::adjustPositionForStart(const Position& currentPosition, Node* endContainerNode)
{
    Ref treeScope = endContainerNode->treeScope();

    ASSERT(&currentPosition.containerNode()->treeScope() != treeScope.ptr());
    
    if (RefPtr ancestor = treeScope->ancestorNodeInThisScope(currentPosition.containerNode())) {
        if (ancestor->contains(endContainerNode))
            return positionBeforeNode(*ancestor);
        return positionAfterNode(*ancestor);
    }

    if (RefPtr firstChild = treeScope->rootNode().firstChild())
        return positionBeforeNode(*firstChild);

    return Position();
}

static bool isInUserAgentShadowRootOrHasEditableShadowAncestor(Node& node)
{
    RefPtr shadowRoot = node.containingShadowRoot();
    if (!shadowRoot)
        return false;

    if (shadowRoot->mode() == ShadowRootMode::UserAgent)
        return true;

    for (RefPtr currentNode = node; currentNode; currentNode = currentNode->parentOrShadowHostNode()) {
        if (currentNode->hasEditableStyle())
            return true;
    }
    return false;
}

void VisibleSelection::adjustSelectionToAvoidCrossingShadowBoundaries()
{
    if (m_start.isNull() || m_end.isNull())
        return;

    Ref startNode = *m_start.anchorNode();
    Ref endNode = *m_end.anchorNode();
    if (&startNode->treeScope() == &endNode->treeScope())
        return;

    if (!isInUserAgentShadowRootOrHasEditableShadowAncestor(startNode)
        && !isInUserAgentShadowRootOrHasEditableShadowAncestor(endNode))
        return;

    // Correct the focus if necessary.
    if (m_anchorIsFirst) {
        m_extent = adjustPositionForEnd(m_end, protect(m_start.containerNode()).get());
        m_end = m_extent;
    } else {
        m_extent = adjustPositionForStart(m_start, protect(m_end.containerNode()).get());
        m_start = m_extent;
    }
    m_focus = m_extent;
}

bool VisibleSelection::isContentEditable() const
{
    return isEditablePosition(start());
}

bool VisibleSelection::hasEditableStyle() const
{
    if (RefPtr containerNode = start().containerNode())
        return containerNode->hasEditableStyle();
    return false;
}

bool VisibleSelection::isContentRichlyEditable() const
{
    return isRichlyEditablePosition(start());
}

Element* VisibleSelection::rootEditableElement() const
{
    return editableRootForPosition(start());
}

Node* VisibleSelection::nonBoundaryShadowTreeRootNode() const
{
    return start().deprecatedNode() && !start().deprecatedNode()->isShadowRoot() ? start().deprecatedNode()->nonBoundaryShadowTreeRootNode() : nullptr;
}

bool VisibleSelection::isInPasswordField() const
{
    RefPtr textControl = dynamicDowncast<HTMLInputElement>(enclosingTextFormControl(start()));
    return textControl && textControl->isPasswordField();
}

bool VisibleSelection::canEnableWritingSuggestions() const
{
    if (RefPtr formControl = enclosingTextFormControl(start()))
        return formControl->isWritingSuggestionsEnabled();

    RefPtr containerNode = start().containerNode();
    if (!containerNode)
        return false;

    if (RefPtr element = dynamicDowncast<Element>(containerNode.get()))
        return element->isWritingSuggestionsEnabled();

    if (RefPtr element = containerNode->parentElement())
        return element->isWritingSuggestionsEnabled();

    return false;
}

bool VisibleSelection::isInAutoFilledAndViewableField() const
{
    if (RefPtr input = dynamicDowncast<HTMLInputElement>(enclosingTextFormControl(start())))
        return input->autofilledAndViewable();
    return false;
}

#if ENABLE(TREE_DEBUGGING)

void VisibleSelection::debugPosition() const
{
    fprintf(stderr, "VisibleSelection ===============\n");

    if (!m_start.anchorNode())
        SAFE_FPRINTF(stderr, "pos:   null");
    else if (m_start == m_end) {
        SAFE_FPRINTF(stderr, "pos:   %s ", m_start.anchorNode()->nodeName().utf8());
        m_start.showAnchorTypeAndOffset();
    } else {
        SAFE_FPRINTF(stderr, "start: %s ", m_start.anchorNode()->nodeName().utf8());
        m_start.showAnchorTypeAndOffset();
        SAFE_FPRINTF(stderr, "end:   %s ", m_end.anchorNode()->nodeName().utf8());
        m_end.showAnchorTypeAndOffset();
    }

    fprintf(stderr, "================================\n");
}

String VisibleSelection::debugDescription() const
{
    if (isNone())
        return "<none>"_s;
    return makeString("from "_s, start().debugDescription(), " to "_s, end().debugDescription());
}

void VisibleSelection::showTreeForThis() const
{
    if (RefPtr startAnchorNode = start().anchorNode()) {
        startAnchorNode->showTreeAndMark(startAnchorNode.get(), "S"_s, protect(end().anchorNode()).get(), "E"_s);
        SAFE_FPRINTF(stderr, "start: ");
        start().showAnchorTypeAndOffset();
        SAFE_FPRINTF(stderr, "end: ");
        end().showAnchorTypeAndOffset();
    }
}

#endif

TextStream& operator<<(TextStream& ts, const VisibleSelection& v)
{
    TextStream::GroupScope scope(ts);
    ts << "VisibleSelection "_s << &v;

    ts.dumpProperty("base"_s, v.base());
    ts.dumpProperty("extent"_s, v.extent());
    ts.dumpProperty("start"_s, v.start());
    ts.dumpProperty("end"_s, v.end());

    return ts;
}

} // namespace WebCore

#if ENABLE(TREE_DEBUGGING)

void showTree(const WebCore::VisibleSelection& sel)
{
    sel.showTreeForThis();
}

void showTree(const WebCore::VisibleSelection* sel)
{
    if (sel)
        sel->showTreeForThis();
}

#endif
