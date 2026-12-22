// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <wtf/FastMalloc.h>

namespace WebCore {
namespace LayoutIntegration {

class LineLayout;

// What line layout keeps for a block between layouts: the formatting state, the inline items, the constraints and the
// record of what changed since the last layout. Layout defines and fills it (LineLayoutState in
// layout/algorithms/g5/modern/LineLayoutState.h); LineLayout, which publishes the lines to the render tree, owns it and
// asks only these questions.
class LineLayoutWork {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(LineLayoutWork);
public:
    virtual ~LineLayoutWork() = default;

    // Something the lines were made from changed since they were made.
    virtual bool isDamaged() const = 0;
    // The change removed boxes from the tree that the published lines still name.
    virtual bool hasDetachedContent() const = 0;
    // The line layout is being destroyed: detaches the published lines and drops the layout state and boxes of the block.
    virtual void tearDown(LineLayout&) = 0;
};

} // namespace LayoutIntegration
} // namespace WebCore
