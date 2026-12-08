// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// G4 D4: shared anchor resolution stage. Synchronous evaluation facts live in
// AnchorEvaluationInputs; AnchorEvaluationContext replaces the frozen anchorFacts API.

#include <cstdint>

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

} // namespace WebCore::Style
