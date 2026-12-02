// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/AnchorPositionEvaluator.h>
#include <WebCore/LayoutRect.h>

// Upper entry points initially forward to the existing implementation so the
// build wiring and mechanical caller handoff remain independently buildable.
namespace WebCore::StyleCompose {
class StyleAnchorSessionAdapter {
public:
    static std::optional<double> evaluate(Style::BuilderState& state, std::optional<Style::ScopedName> name, Style::AnchorPositionEvaluator::Side side) { return Style::AnchorPositionEvaluator::evaluate(state, name, side); }
    static std::optional<double> evaluateSize(Style::BuilderState& state, std::optional<Style::ScopedName> name, std::optional<Style::AnchorSizeDimension> dimension) { return Style::AnchorPositionEvaluator::evaluateSize(state, name, dimension); }
    static void updateAnchorPositioningStatesAfterInterleavedLayout(Document& document, Style::AnchorPositionedStates& states) { return Style::AnchorPositionEvaluator::updateAnchorPositioningStatesAfterInterleavedLayout(document, states); }
    static HashMap<WeakStyleable, size_t> recordLastSuccessfulPositionOptions(const SingleThreadWeakHashSet<const RenderBox>& boxes) { return Style::AnchorPositionEvaluator::recordLastSuccessfulPositionOptions(boxes); }
};
} // namespace WebCore::StyleCompose
