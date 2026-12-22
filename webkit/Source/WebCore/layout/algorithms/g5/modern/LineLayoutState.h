// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include "BlockFormattingState.h"
#include "InlineContentCache.h"
#include "InlineDamage.h"
#include "InlineFormattingConstraints.h"
#include "LayoutIntegrationBoxGeometryUpdater.h"
#include "LayoutState.h"
#include <WebCore/LayoutIntegrationLineLayoutWork.h>
#include <wtf/WeakPtr.h>

namespace WebCore {
namespace LayoutIntegration {

// Line layout's state for one block, kept by the block's LineLayout (see LineLayoutWork). LineLayout::state() returns it to
// the layout half of LineLayout, the only code that uses the members.
class LineLayoutState final : public LineLayoutWork {
public:
    LineLayoutState(Layout::LayoutState& state, Layout::ElementBox& rootLayoutBox)
        : layoutState(state)
        , blockFormattingState(state.ensureBlockFormattingState(rootLayoutBox))
        , inlineContentCache(state.inlineContentCache(rootLayoutBox))
        , boxGeometryUpdater(state, rootLayoutBox)
    {
    }

    bool isDamaged() const final { return !!lineDamage; }
    bool hasDetachedContent() const final { return lineDamage && lineDamage->hasDetachedContent(); }
    void tearDown(LineLayout&) final;

    WeakPtr<Layout::LayoutState> layoutState;
    Layout::BlockFormattingState& blockFormattingState;
    Layout::InlineContentCache& inlineContentCache;
    std::optional<Layout::ConstraintsForInlineContent> inlineContentConstraints;
    // FIXME: This should be part of LayoutState.
    std::unique_ptr<Layout::InlineDamage> lineDamage;
    BoxGeometryUpdater boxGeometryUpdater;
};

} // namespace LayoutIntegration
} // namespace WebCore
