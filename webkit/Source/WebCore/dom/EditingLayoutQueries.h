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
enum class EditingRendererKind : uint8_t {
    HasRenderer,
    Inline,
    Table,
    TableCell,
    TableRow,
    TableSection,
    TableColumn,
    ListItem,
    BlockFlow,
    Image,
    HorizontalRule,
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
// there is no layout: positions are returned as they are (nothing is a rendered candidate), a selection is
// validated without canonicalisation, and the text of a range is the character data it contains.
class EditingLayoutQueries {
public:
    virtual OptionSet<EditingRendererKind> rendererKinds(const Node&) = 0;

    // Position's line-box readers (Position::upstream, downstream, isCandidate) and VisiblePosition::canonicalPosition.
    virtual Position upstream(const Position&, EditingBoundaryCrossingRule) = 0;
    virtual Position downstream(const Position&, EditingBoundaryCrossingRule) = 0;
    virtual bool isCandidate(const Position&, AllowUserSelectNone) = 0;
    virtual Position canonicalPosition(const Position&, AllowUserSelectNone) = 0;

    // The body of VisibleSelection::validate (canonicalisation, granularity expansion, editing boundaries).
    virtual void validateSelection(VisibleSelection&, TextGranularity) = 0;

    // TextIterator's rendered text (plainText and its siblings of TextIterator.h).
    virtual String plainText(const SimpleRange&, TextIteratorBehaviors, bool isDisplayString) = 0;
    virtual SimpleRange findPlainText(const SimpleRange&, const String&, FindOptions) = 0;
    virtual uint64_t characterCount(const SimpleRange&, TextIteratorBehaviors) = 0;
    virtual CharacterRange characterRange(const BoundaryPoint& start, const SimpleRange&, TextIteratorBehaviors) = 0;
    virtual BoundaryPoint resolveCharacterLocation(const SimpleRange& scope, uint64_t, TextIteratorBehaviors) = 0;
    virtual Vector<EditingTextRun> textRuns(const SimpleRange&) = 0;

protected:
    ~EditingLayoutQueries() = default;
};

} // namespace WebCore
