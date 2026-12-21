// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 U. The typed operation family of the render tree builder.
//
// The builder (rendertree) creates, attaches, detaches, normalizes and destroys renderers. It never runs
// layout. The one thing it used to do that belongs to layout is telling the inline layout of a block that a
// renderer was inserted into or removed from its inline content: that decides whether the lines already
// built stay valid, and it reads and edits the line layout's own structures. That is
// RenderTreeBuilderLayoutClient::invalidateLineLayoutAfterTreeMutation (boxlayout).
//
// A tree whose context never had a layout service has no lines (only layout makes them), so the builder
// asks the family only when a layout service was installed at some point (layoutServiceNeverInstalled in
// InlineRendererStageState.h) and otherwise does nothing: building a tree needs no layout engine. After a
// layout service was installed and then detached, the lines are still there, and the request needs the
// service, as every other layout operation does (a capability assertion).

#include "RenderStageServices.h"

namespace WebCore {

class RenderObject;

enum class IsRemoval : bool { No, Yes };

class RenderTreeBuilderLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // Called after `renderer` was inserted into (IsRemoval::No) or is about to be removed from (IsRemoval::Yes)
    // its parent. Keeps the block's inline layout in step with the tree or drops it so the next layout rebuilds it.
    virtual void invalidateLineLayoutAfterTreeMutation(RenderObject& renderer, IsRemoval isRemoval) = 0;
};

void installRenderTreeBuilderLayoutFamily(RenderStageServices&);

} // namespace WebCore
