/*
 * Copyright (C) 2004, 2015 Apple Inc. All rights reserved.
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

#pragma once

#include <WebCore/SelectionType.h>
#include <WebCore/TextGranularity.h>
#include <WebCore/EditingBoundary.h>
#include <WebCore/Position.h>

namespace WebCore {

// On Mac, Shift-arrow keys move the anchor in a strongly directional selection
// and moves either end to always extend in a weakly directional or non-directional selection.
// FIXME: Add Weak.
enum class Directionality : uint8_t { None, Strong };

enum class SelectionDirection : uint8_t { Forward, Backward, Right, Left };

class VisibleSelection {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(VisibleSelection);
public:
    WEBCORE_EXPORT VisibleSelection();
    static const VisibleSelection& NODELETE emptySelection();

    static constexpr auto defaultAffinity = Affinity::Downstream;

    VisibleSelection(const Position& anchor, const Position& focus, Affinity = defaultAffinity, Directionality = Directionality::None);

    // FIXME: A caret selection never has direction so we should remove the Directionality argument from this function.
    VisibleSelection(const Position&, Affinity, Directionality = Directionality::None);
    WEBCORE_EXPORT VisibleSelection(const SimpleRange&, Affinity = defaultAffinity, Directionality = Directionality::None);

    // G3 Z2 (Z36): VisiblePosition is above render, so no domtree header may name it. The constructors and setters that took VisiblePositions
    // are templates over anything that has a deepEquivalent() and an affinity() (that is, VisiblePosition): fully defined here, instantiated
    // only by the editing code above render, never by a domtree translation unit. They forward what the VisiblePosition overloads forwarded.
    template<typename VisiblePositionType> requires requires (const VisiblePositionType& position) { position.deepEquivalent(); position.affinity(); }
    VisibleSelection(const VisiblePositionType& position, Directionality directionality = Directionality::None)
        : VisibleSelection(position.deepEquivalent(), position.affinity(), directionality) { }
    template<typename AnchorType, typename FocusType> requires requires (const AnchorType& anchor, const FocusType& focus) { anchor.deepEquivalent(); anchor.affinity(); focus.deepEquivalent(); }
    VisibleSelection(const AnchorType& anchor, const FocusType& focus, Directionality directionality = Directionality::None)
        : VisibleSelection(anchor.deepEquivalent(), focus.deepEquivalent(), anchor.affinity(), directionality) { }
    // A lone Position was converted to a VisiblePosition (canonicalised, downstream) first; the editing layer does the canonicalisation.
    explicit VisibleSelection(const Position&, Directionality = Directionality::None);

    WEBCORE_EXPORT static VisibleSelection selectionFromContentsOfNode(Node*);

    void setAffinity(Affinity affinity) { m_affinity = affinity; }
    Affinity affinity() const { return m_affinity; }

    // FIXME: Move to the terms "focus" and "anchor" instead of "base" and "extent".

    void setBase(const Position&);
    template<typename VisiblePositionType> requires requires (const VisiblePositionType& position) { position.deepEquivalent(); position.affinity(); }
    void setBase(const VisiblePositionType& position) { setBase(position.deepEquivalent()); }
    void setExtent(const Position&);
    template<typename VisiblePositionType> requires requires (const VisiblePositionType& position) { position.deepEquivalent(); position.affinity(); }
    void setExtent(const VisiblePositionType& position) { setExtent(position.deepEquivalent()); }

    // These functions return the values that were passed in, without the canonicalization done by VisiblePosition.
    // FIXME: When we expand granularity, we canonicalize as a side effect, so expanded values have been made canonical.
    // FIXME: Replace start/range/base/end/firstRange with these, renaming these to the shorter names.
    const Position& NODELETE uncanonicalizedStart() const LIFETIME_BOUND;
    const Position& NODELETE uncanonicalizedEnd() const LIFETIME_BOUND;
    const Position& anchor() const LIFETIME_BOUND { return m_anchor; }
    const Position& focus() const LIFETIME_BOUND { return m_focus; }
    WEBCORE_EXPORT std::optional<SimpleRange> range() const;

    // FIXME: Rename these to include the word "canonical" or remove.
    const Position& base() const LIFETIME_BOUND { return m_base; }
    const Position& extent() const LIFETIME_BOUND { return m_extent; }
    const Position& start() const LIFETIME_BOUND { return m_start; }
    const Position& end() const LIFETIME_BOUND { return m_end; }

    SelectionType type() const { return m_type; }

    bool isNone() const { return type() == SelectionType::None; }
    bool isCaret() const { return type() == SelectionType::Caret; }
    bool isRange() const { return type() == SelectionType::Range; }

    bool isCaretOrRange() const { return !isNone(); }
    bool isNonOrphanedRange() const { return isRange() && !start().isOrphan() && !end().isOrphan(); }
    bool isNoneOrOrphaned() const { return isNone() || start().isOrphan() || end().isOrphan(); }
    bool NODELETE isOrphan() const;

    RefPtr<Document> NODELETE document() const;

    bool isBaseFirst() const { return m_anchorIsFirst; }

    Directionality directionality() const { return m_directionality; }
    void setDirectionality(Directionality directionality) { m_directionality = directionality; }

    WEBCORE_EXPORT bool expandUsingGranularity(TextGranularity granularity);

    // FIXME: Rename to include the word "canonical" and remove the word "first" or remove.
    // We don't yet support multi-range selections, so we only ever have one range to return.
    WEBCORE_EXPORT std::optional<SimpleRange> firstRange() const;

    // FIXME: Most callers probably don't want this function, and should use range instead.
    // This function contracts the range around text and moves the caret upstream before returning the range.
    WEBCORE_EXPORT std::optional<SimpleRange> toNormalizedRange() const;

    WEBCORE_EXPORT Element* rootEditableElement() const;
    WEBCORE_EXPORT bool isContentEditable() const;
    WEBCORE_EXPORT bool hasEditableStyle() const;
    WEBCORE_EXPORT bool isContentRichlyEditable() const;

    // Returns a shadow tree node for legacy shadow trees, a child of the
    // ShadowRoot node for new shadow trees, or 0 for non-shadow trees.
    Node* NODELETE nonBoundaryShadowTreeRootNode() const;

    WEBCORE_EXPORT bool isInPasswordField() const;
    WEBCORE_EXPORT bool isInAutoFilledAndViewableField() const;

    WEBCORE_EXPORT bool canEnableWritingSuggestions() const;

    WEBCORE_EXPORT static Position adjustPositionForEnd(const Position& currentPosition, Node* startContainerNode);
    WEBCORE_EXPORT static Position adjustPositionForStart(const Position& currentPosition, Node* startContainerNode);

#if ENABLE(TREE_DEBUGGING)
    void debugPosition() const;
    String debugDescription() const;
    void showTreeForThis() const;
#endif

    void setWithoutValidation(const Position&, const Position&);

private:
    friend class EditingLayoutQueries; // validateSelectionWithoutLayout
    friend class VisibleSelectionLayout; // the layout half (rendering/editing/VisibleSelectionLayout.cpp): canonicalisation, granularity, editing boundaries
    // The DOM half (VisibleSelection.cpp) hands the validation to EditingLayoutQueries::validateSelection; the render layer runs
    // VisibleSelectionLayout::validateInLayout, which canonicalises and expands.
    void validate(TextGranularity = TextGranularity::CharacterGranularity);

    // Support method for validate()
    void adjustSelectionToAvoidCrossingShadowBoundaries();

    // We store only Positions because VisibleSelection is used to store values in
    // editing commands for use when undoing the command. We need to be able to store
    // a selection that, while currently invalid, will be valid once the changes are undone.

    // FIXME: Consider doing canonicalization only as part of editing operations, and keeping all selection endpoints non-canonical outside of that code.
    // FIXME: Rename m_base to m_canonicalAnchor.
    // FIXME: Rename m_extent to m_canonicalFocus.
    Position m_anchor; // Where the first click happened.
    Position m_focus; // Where the end click/release happened.
    Position m_base; // Anchor, canonical, not yet expended to respect granularity.
    Position m_extent; // Focus, canonical, but not expended to respect granularity.
    Position m_start; // First of anchor and focus, caonicalized and expanded to respect granularity.
    Position m_end; // Last of anchor and focus, caonicalized and expanded to respect granularity.

    Affinity m_affinity { defaultAffinity };

    // These are cached, can be recalculated by validate()
    SelectionType m_type { SelectionType::None };
    bool m_anchorIsFirst { true }; // True if the anchor is before the focus. FIXME: Rename to m_anchorIsBeforeFocus since that's what the comment says.
    Directionality m_directionality { Directionality::None };
};

inline bool operator==(const VisibleSelection& a, const VisibleSelection& b)
{
    return a.start() == b.start() && a.end() == b.end() && a.affinity() == b.affinity() && a.isBaseFirst() == b.isBaseFirst() && a.directionality() == b.directionality();
}

WEBCORE_EXPORT WTF::TextStream& operator<<(WTF::TextStream&, const VisibleSelection&);

} // namespace WebCore

#if ENABLE(TREE_DEBUGGING)
// Outside the WebCore namespace for ease of invocation from the debugger.
void showTree(const WebCore::VisibleSelection&);
void showTree(const WebCore::VisibleSelection*);
#endif
