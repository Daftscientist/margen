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

enum class AnchorPositionResolutionStage : uint8_t {
    // Initial state, we've found which anchors the element uses, but we haven't
    // resolved anchor names to the concrete elements.
    FindAnchors,

    // State when an anchor-positioned element has resolved its anchors,
    // but its anchor(s) is/are also anchor-positioned. The element waits
    // here until the its anchor(s) is/are Positioned, in which case it'll
    // transition to Resolved.
    WaitingForAnchorToBePositioned,

    // The anchor-positioned element has resolved the anchors it refers to, and
    // the anchors are also at Positioned stage, if they themselves are anchor-positioned.
    Resolved,

    // The anchor-positioned element has been laid out and its position determined.
    // This occurs after a Resolved element went through the layout process.
    Positioned,
};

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
