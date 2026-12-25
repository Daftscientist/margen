// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "document_editing_services.h"

#include "BoundaryPointInlines.h"
#include "Document.h"
#include "EditingLayoutQueries.h"
#include "Position.h"
#include "PositionInlines.h"
#include "RenderStageServices.h"
#include "RenderView.h"
#include "RenderViewOf.h"
#include "SimpleRange.h"
#include "VisibleSelection.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {

EditingLayoutQueries& renderEditingServices(); // rendering/editing/RenderEditingServices.cpp

namespace {

// The renderers can only answer when there are lines of text, so a tree without a layout engine does not count.
EditingLayoutQueries& servicesOf(const Document* document)
{
    CheckedPtr view = document ? renderViewOf(*document) : nullptr;
    return view && !layoutServiceNeverInstalled(*view) ? renderEditingServices() : nullEditingLayoutQueries();
}

EditingLayoutQueries& servicesOf(const Node& node) { return servicesOf(&node.document()); }
EditingLayoutQueries& servicesOf(const Position& position) { return servicesOf(position.document()); }
EditingLayoutQueries& servicesOf(const SimpleRange& range) { return servicesOf(&range.start.document()); }

class EditingServicesByDocument final : public EditingLayoutQueries {
public:
    OptionSet<EditingRendererKind> rendererKinds(const Node& node) final { return servicesOf(node).rendererKinds(node); }

    int previousOffset(const Node& node, unsigned current) final { return servicesOf(node).previousOffset(node, current); }
    int previousOffsetForBackwardDeletion(const Node& node, unsigned current) final { return servicesOf(node).previousOffsetForBackwardDeletion(node, current); }
    int nextOffset(const Node& node, unsigned current) final { return servicesOf(node).nextOffset(node, current); }

    Position upstream(const Position& position, EditingBoundaryCrossingRule rule) final { return servicesOf(position).upstream(position, rule); }
    Position downstream(const Position& position, EditingBoundaryCrossingRule rule) final { return servicesOf(position).downstream(position, rule); }
    bool isCandidate(const Position& position, AllowUserSelectNone allowUserSelectNone) final { return servicesOf(position).isCandidate(position, allowUserSelectNone); }
    Position canonicalPosition(const Position& position, AllowUserSelectNone allowUserSelectNone) final { return servicesOf(position).canonicalPosition(position, allowUserSelectNone); }
    Position nextVisuallyDistinctCandidate(const Position& position) final { return servicesOf(position).nextVisuallyDistinctCandidate(position); }
    Position adjustedSelectionStartForStyleComputation(const VisibleSelection& selection) final { return servicesOf(selection.start()).adjustedSelectionStartForStyleComputation(selection); }

    // A selection that is being validated has its anchor and focus, and no start and end yet.
    void validateSelection(VisibleSelection& selection, TextGranularity granularity) final { servicesOf(selection.anchor()).validateSelection(selection, granularity); }

    std::optional<std::pair<Position, Position>> expandedRangeEndpoints(const Position& start, const Position& end, const String& unit) final { return servicesOf(start).expandedRangeEndpoints(start, end, unit); }

    String plainText(const SimpleRange& range, TextIteratorBehaviors behaviors, bool isDisplayString) final { return servicesOf(range).plainText(range, behaviors, isDisplayString); }
    SimpleRange findPlainText(const SimpleRange& range, const String& target, FindOptions options) final { return servicesOf(range).findPlainText(range, target, options); }
    uint64_t characterCount(const SimpleRange& range, TextIteratorBehaviors behaviors) final { return servicesOf(range).characterCount(range, behaviors); }
    CharacterRange characterRange(const BoundaryPoint& start, const SimpleRange& range, TextIteratorBehaviors behaviors) final { return servicesOf(range).characterRange(start, range, behaviors); }
    BoundaryPoint resolveCharacterLocation(const SimpleRange& scope, uint64_t location, TextIteratorBehaviors behaviors) final { return servicesOf(scope).resolveCharacterLocation(scope, location, behaviors); }
    Vector<EditingTextRun> textRuns(const SimpleRange& range) final { return servicesOf(range).textRuns(range); }

    // A search in a string, which asks no document.
    bool containsPlainText(const String& document, const String& target, FindOptions options) final { return nullEditingLayoutQueries().containsPlainText(document, target, options); }
};

} // namespace

EditingLayoutQueries& editingServicesByDocument()
{
    static NeverDestroyed<EditingServicesByDocument> services;
    return services.get();
}

} // namespace WebCore
