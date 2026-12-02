// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// G4 D4: copied anchor geometry for style-time anchor()/anchor-size() evaluation.
// Name selection, legality and fallback mapping stay in style (P4); render
// traversal, scroll/sticky snapshots and layout invalidation move to rendering/anchors.

#include <WebCore/LayoutRect.h>
#include <WebCore/ScopedName.h>
#include "StyleRenderInputs.h"

namespace WebCore::Style {

// Opaque redeclaration of the enum defined in AnchorPositionEvaluator.h today
// (FindAnchors, WaitingForAnchorToBePositioned, Resolved, Positioned). P4 moves
// the definition here atomically with its consumers; the underlying type matches.
enum class AnchorPositionResolutionStage : uint8_t;

struct StyleAnchorInputs {
    std::optional<StyleElementIdentity> resolvedAnchor; // nullopt: missing/invalid anchor
    std::optional<ScopedName> name;
    AnchorPositionResolutionStage stage { };            // FindAnchors
    std::optional<WebCore::LayoutRect> anchorRect;
    std::optional<WebCore::LayoutRect> containingBlockRect;
    std::optional<WebCore::WritingMode> containingBlockWritingMode;
    std::optional<WebCore::WritingMode> anchoredWritingMode;
    float zoom { 1 };
    WebCore::LayoutSize scrollCompensation;
    bool isVisible { true };
    bool overflowsContainingBlock { false };
    std::optional<WebCore::LayoutSize> positionOptionAvailableSize;
    std::optional<unsigned> previousSuccessfulPositionOption;
};

} // namespace WebCore::Style
