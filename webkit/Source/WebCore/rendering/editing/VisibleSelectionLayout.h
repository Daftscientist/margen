// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/EditingBoundary.h>
#include <WebCore/TextGranularity.h>
#include <WebCore/VisiblePosition.h>
#include <WebCore/VisibleSelection.h>

namespace WebCore {

// G3 Z2, Z36: the upper members of VisibleSelection. They were declared in dom/editing/VisibleSelection.h (a domtree header) and
// defined here (rendering/editing/VisibleSelectionLayout.cpp, which canonicalises through VisiblePosition and reads line boxes), which
// domtree cannot do. The layout members are statics of a friend class; the members that built or returned VisiblePositions are
// free functions. Bodies unchanged (the receiver is the first argument).
class VisibleSelectionLayout {
public:
    // VisibleSelection::validate()'s body, run by RenderEditingServices::validateSelection.
    static void validateInLayout(VisibleSelection&, TextGranularity);
    static bool isAll(const VisibleSelection&, EditingBoundaryCrossingRule);
    static void appendTrailingWhitespace(VisibleSelection&);

private:
    static void setBaseAndExtentToDeepEquivalents(VisibleSelection&);
    static void adjustSelectionRespectingGranularity(VisibleSelection&, TextGranularity);
    static void updateSelectionType(VisibleSelection&);
    static void adjustSelectionToAvoidCrossingEditingBoundaries(VisibleSelection&);
};

WEBCORE_EXPORT bool isAll(const VisibleSelection&, EditingBoundaryCrossingRule);
void appendTrailingWhitespace(VisibleSelection&);

inline VisiblePosition visibleStartOf(const VisibleSelection& selection) { return VisiblePosition(selection.start(), selection.isRange() ? Affinity::Downstream : selection.affinity()); }
inline VisiblePosition visibleEndOf(const VisibleSelection& selection) { return VisiblePosition(selection.end(), selection.isRange() ? Affinity::Upstream : selection.affinity()); }
inline VisiblePosition visibleBaseOf(const VisibleSelection& selection) { return VisiblePosition(selection.base(), selection.isRange() ? (selection.isBaseFirst() ? Affinity::Upstream : Affinity::Downstream) : selection.affinity()); }
inline VisiblePosition visibleExtentOf(const VisibleSelection& selection) { return VisiblePosition(selection.extent(), selection.isRange() ? (selection.isBaseFirst() ? Affinity::Downstream : Affinity::Upstream) : selection.affinity()); }

inline VisiblePositionRange visiblePositionRange(const VisibleSelection& selection) { return { visibleStartOf(selection), visibleEndOf(selection) }; }

} // namespace WebCore
