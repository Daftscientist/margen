// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/CharacterRange.h>
#include <WebCore/EditingBoundary.h>
#include <WebCore/FindOptions.h>
#include <WebCore/TextAffinity.h>
#include <WebCore/TextGranularity.h>
#include <WebCore/TextIteratorBehavior.h>
#include <cstdint>
#include <optional>
#include <utility>
#include <wtf/Forward.h>
#include <wtf/OptionSet.h>
#include <wtf/RefPtr.h>
#include <wtf/Vector.h>

namespace WebCore {

class Node;
class Position;
class VisiblePosition;
class VisibleSelection;
struct BoundaryPoint;
struct SimpleRange;

enum class AllowUserSelectNone : bool;

// G3 ED (decision O3 (b)): which kind of renderer a node has, as the DOM half of the editing model asks it where it
// reads the renderer's class today (renderer()->isInline(), isRenderTable(), ...). Unset: the node has no renderer.
enum class EditingRendererKind : uint16_t {
    HasRenderer = 1 << 0,
    Inline = 1 << 1,
    Table = 1 << 2,
    TableCell = 1 << 3,
    TableRow = 1 << 4,
    TableSection = 1 << 5,
    TableColumn = 1 << 6,
    ListItem = 1 << 7,
    BlockFlow = 1 << 8,
    Image = 1 << 9,
    HorizontalRule = 1 << 10,
    CanHaveChildren = 1 << 11,
};

// One text run of a text iteration: the text node and the offsets of the run in it.
struct EditingTextRun {
    RefPtr<Node> node;
    unsigned startOffset { 0 };
    unsigned endOffset { 0 };
};

// G3 ED (P0b): the half of the editing model that reads line boxes and renderers (decision O3 (b)). The DOM half
// (Position's container logic, Range boundaries, markup, the editability predicates of Editing.cpp) stays in dom/;
// everything that needs a rendered position (Position::upstream/downstream/isCandidate, the canonicalisation of a
// VisiblePosition, VisibleSelection validation, TextIterator's rendered text) moves above render
// (rendering/editing/), and the DOM half reaches it through this interface (DOMRenderLayer::editingLayout()). Each
// operation is the body that the DOM function ran against the render tree, moved unchanged. With no render layer
// there is no layout (nullEditingLayoutQueries(), the domtree-standalone contract): nothing is a rendered candidate, so
// the canonical position of anything is null and Range::expand finds no container (TypeError, as without renderers),
// upstream/downstream leave a position where it is, a selection is validated without canonicalisation, and the text of
// a range is the character data it contains (characterCount, characterRange and plainText agree on it).
class EditingLayoutQueries {
public:
    virtual OptionSet<EditingRendererKind> rendererKinds(const Node&) = 0;

    // RenderObject::previousOffset, previousOffsetForBackwardDeletion and nextOffset of the node's renderer (how a caret
    // steps through the text it renders); a node without a renderer steps by one.
    virtual int previousOffset(const Node&, unsigned current) = 0;
    virtual int previousOffsetForBackwardDeletion(const Node&, unsigned current) = 0;
    virtual int nextOffset(const Node&, unsigned current) = 0;

    // Position's line-box readers (Position::upstream, downstream, isCandidate) and VisiblePosition::canonicalPosition.
    virtual Position upstream(const Position&, EditingBoundaryCrossingRule) = 0;
    virtual Position downstream(const Position&, EditingBoundaryCrossingRule) = 0;
    virtual bool isCandidate(const Position&, AllowUserSelectNone) = 0;
    virtual Position canonicalPosition(const Position&, AllowUserSelectNone) = 0;
    // nextVisuallyDistinctCandidate() of Editing.h with its default (SkipDisplayContents::No): the next position a caret can occupy that
    // is visually distinct from the given one; null when there is none (and with no layout).
    virtual Position nextVisuallyDistinctCandidate(const Position&) = 0;
    // adjustedSelectionStartForStyleComputation() of Editing.h: where the style at the start of a selection is read.
    virtual Position adjustedSelectionStartForStyleComputation(const VisibleSelection&) = 0;

    // The body of VisibleSelection::validate (canonicalisation, granularity expansion, editing boundaries).
    virtual void validateSelection(VisibleSelection&, TextGranularity) = 0;

    // Range::expand(): the endpoints of a range expanded to the word, sentence, block or document around them (the VisiblePosition
    // unit functions of VisibleUnits.h). nullopt for an unknown unit: the range stays as it is.
    virtual std::optional<std::pair<Position, Position>> expandedRangeEndpoints(const Position& start, const Position& end, const String& unit) = 0;

    // TextIterator's rendered text (plainText and its siblings of TextIterator.h).
    virtual String plainText(const SimpleRange&, TextIteratorBehaviors, bool isDisplayString) = 0;
    virtual SimpleRange findPlainText(const SimpleRange&, const String&, FindOptions) = 0;
    virtual uint64_t characterCount(const SimpleRange&, TextIteratorBehaviors) = 0;
    virtual CharacterRange characterRange(const BoundaryPoint& start, const SimpleRange&, TextIteratorBehaviors) = 0;
    virtual BoundaryPoint resolveCharacterLocation(const SimpleRange& scope, uint64_t, TextIteratorBehaviors) = 0;
    virtual Vector<EditingTextRun> textRuns(const SimpleRange&) = 0;
    // containsPlainText(): the search of TextIterator.h over a string (WebVTT cue text), no layout involved.
    virtual bool containsPlainText(const String& document, const String& target, FindOptions) = 0;

protected:
    ~EditingLayoutQueries() = default;

    // The validation of a selection with no layout (the null implementation): the anchor and the focus as they are,
    // in tree order, with no canonicalisation or granularity expansion. Defined in VisibleSelection.cpp.
    static void validateSelectionWithoutLayout(VisibleSelection&);
};

// The editing layer of a document without layout (what DOMLayerRegistry::render().editingLayout() answers while no render layer is
// registered): defined in DOMLayerRegistry.cpp, reachable for the plumbing check of its contract.
EditingLayoutQueries& nullEditingLayoutQueries();

} // namespace WebCore
