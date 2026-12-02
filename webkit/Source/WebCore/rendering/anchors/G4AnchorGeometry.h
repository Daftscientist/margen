// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/AnchorPositionEvaluator.h>
#include <WebCore/LayoutRect.h>
#include <WebCore/RenderBoxModelObject.h>

// Upper entry points initially forward to the existing implementation so the
// build wiring and mechanical caller handoff remain independently buildable.
namespace WebCore {
class G4AnchorGeometry {
public:
    static LayoutRect computeAnchorRectRelativeToContainingBlock(CheckedRef<const RenderBoxModelObject> anchor, const RenderLayerModelObject& container, const RenderBox& anchored) { return Style::AnchorPositionEvaluator::computeAnchorRectRelativeToContainingBlock(anchor, container, anchored); }
    static bool overflowsInsetModifiedContainingBlock(const RenderBox& box) { return Style::AnchorPositionEvaluator::overflowsInsetModifiedContainingBlock(box); }
    static bool isDefaultAnchorInvisibleOrClippedByInterveningBoxes(const RenderBox& box) { return Style::AnchorPositionEvaluator::isDefaultAnchorInvisibleOrClippedByInterveningBoxes(box); }
    static CheckedPtr<RenderBoxModelObject> defaultAnchorForBox(const RenderBox& box) { return Style::AnchorPositionEvaluator::defaultAnchorForBox(box); }
    static Style::AnchorToAnchorPositionedMap makeAnchorPositionedForAnchorMap(Style::AnchorPositionedToAnchorMap& map) { return Style::AnchorPositionEvaluator::makeAnchorPositionedForAnchorMap(map); }
};
} // namespace WebCore
