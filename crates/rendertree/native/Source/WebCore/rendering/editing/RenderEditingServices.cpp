// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"

#include "DOMLayerRegistry.h"
#include "Editing.h"
#include "EditingLayout.h"
#include "EditingLayoutQueries.h"
#include "NodeRendererInlines.h"
#include "Position.h"
#include "PositionLayout.h"
#include "RenderDOMServices.h"
#include "RenderObjectInlines.h"
#include "SimpleRange.h"
#include "TextIterator.h"
#include "VisiblePosition.h"
#include "VisibleSelection.h"
#include "VisibleSelectionLayout.h"
#include "VisibleUnits.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {

// G3 ED (decision O3 (b)): the render-layer side of the editing model. Every operation is the body that the DOM half of the
// editing model ran against the render tree before the split, moved unchanged (see EditingLayoutQueries.h).

class RenderEditingServices final : public EditingLayoutQueries {
public:
    static RenderEditingServices& singleton()
    {
        static NeverDestroyed<RenderEditingServices> services;
        return services.get();
    }

    OptionSet<EditingRendererKind> rendererKinds(const Node& node) final
    {
        CheckedPtr renderer = node.renderer();
        if (!renderer)
            return { };
        OptionSet<EditingRendererKind> kinds { EditingRendererKind::HasRenderer };
        if (renderer->isInline())
            kinds.add(EditingRendererKind::Inline);
        if (renderer->isRenderTable())
            kinds.add(EditingRendererKind::Table);
        if (renderer->isRenderTableCell())
            kinds.add(EditingRendererKind::TableCell);
        if (renderer->isRenderTableRow())
            kinds.add(EditingRendererKind::TableRow);
        if (renderer->isRenderTableSection())
            kinds.add(EditingRendererKind::TableSection);
        if (renderer->isRenderTableCol())
            kinds.add(EditingRendererKind::TableColumn);
        if (renderer->isRenderListItem())
            kinds.add(EditingRendererKind::ListItem);
        if (renderer->isRenderBlockFlow())
            kinds.add(EditingRendererKind::BlockFlow);
        if (renderer->isImage())
            kinds.add(EditingRendererKind::Image);
        if (renderer->isHR())
            kinds.add(EditingRendererKind::HorizontalRule);
        if (renderer->canHaveChildren())
            kinds.add(EditingRendererKind::CanHaveChildren);
        return kinds;
    }

    int previousOffset(const Node& node, unsigned current) final { return node.renderer() ? node.renderer()->previousOffset(current) : current - 1; }
    int previousOffsetForBackwardDeletion(const Node& node, unsigned current) final { return node.renderer() ? node.renderer()->previousOffsetForBackwardDeletion(current) : current - 1; }
    int nextOffset(const Node& node, unsigned current) final { return node.renderer() ? node.renderer()->nextOffset(current) : current + 1; }

    Position upstream(const Position& position, EditingBoundaryCrossingRule rule) final { return WebCore::upstream(position, rule); }
    Position downstream(const Position& position, EditingBoundaryCrossingRule rule) final { return WebCore::downstream(position, rule); }
    bool isCandidate(const Position& position, AllowUserSelectNone allowUserSelectNone) final { return WebCore::isCandidate(position, allowUserSelectNone); }
    Position nextVisuallyDistinctCandidate(const Position& position) final { return WebCore::nextVisuallyDistinctCandidate(position); }
    Position adjustedSelectionStartForStyleComputation(const VisibleSelection& selection) final { return WebCore::adjustedSelectionStartForStyleComputation(selection); }
    Position canonicalPosition(const Position& position, AllowUserSelectNone allowUserSelectNone) final { return VisiblePosition::canonicalPosition(position, allowUserSelectNone); }

    std::optional<std::pair<Position, Position>> expandedRangeEndpoints(const Position& startPosition, const Position& endPosition, const String& unit) final
    {
        auto start = VisiblePosition { startPosition };
        auto end = VisiblePosition { endPosition };
        if (unit == "word"_s) {
            start = startOfWord(start);
            end = endOfWord(end);
        } else if (unit == "sentence"_s) {
            start = startOfSentence(start);
            end = endOfSentence(end);
        } else if (unit == "block"_s) {
            start = startOfParagraph(start);
            end = endOfParagraph(end);
        } else if (unit == "document"_s) {
            start = startOfDocument(start);
            end = endOfDocument(end);
        } else
            return std::nullopt;
        return std::pair { start.deepEquivalent(), end.deepEquivalent() };
    }

    void validateSelection(VisibleSelection& selection, TextGranularity granularity) final { VisibleSelectionLayout::validateInLayout(selection, granularity); }

    String plainText(const SimpleRange& range, TextIteratorBehaviors behaviors, bool isDisplayString) final { return WebCore::plainText(range, behaviors, isDisplayString); }
    SimpleRange findPlainText(const SimpleRange& range, const String& target, FindOptions options) final { return WebCore::findPlainText(range, target, options); }
    uint64_t characterCount(const SimpleRange& range, TextIteratorBehaviors behaviors) final { return WebCore::characterCount(range, behaviors); }
    CharacterRange characterRange(const BoundaryPoint& start, const SimpleRange& range, TextIteratorBehaviors behaviors) final { return WebCore::characterRange(start, range, behaviors); }
    BoundaryPoint resolveCharacterLocation(const SimpleRange& scope, uint64_t location, TextIteratorBehaviors behaviors) final { return WebCore::resolveCharacterLocation(scope, location, behaviors); }

    bool containsPlainText(const String& document, const String& target, FindOptions options) final { return WebCore::containsPlainText(document, target, options); }

    Vector<EditingTextRun> textRuns(const SimpleRange& range) final
    {
        Vector<EditingTextRun> runs;
        for (TextIterator iterator(range); !iterator.atEnd(); iterator.advance()) {
            auto currentRange = iterator.range();
            runs.append({ WTF::move(currentRange.start.container), currentRange.start.offset, currentRange.end.offset });
        }
        return runs;
    }
};

EditingLayoutQueries& renderEditingServices()
{
    return RenderEditingServices::singleton();
}

void installRenderEditingServices()
{
    RenderDOMServices::setEditingLayout(RenderEditingServices::singleton());
}

} // namespace WebCore
