/*
 * Copyright (C) 2017-2026 Apple Inc. All rights reserved.
 * Copyright (C) 2015 Google Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

// The layout half of the render tree builder (G5 U): the builder's one line layout request. RenderTreeBuilder
// (rendertree) attaches and detaches renderers and, after each insertion or removal, asks this half to keep
// the inline layout of the block that holds the renderer in step. The function below moved here unchanged
// from rendering/updating/RenderTreeBuilder.cpp (where it was the file-static invalidateLineLayout); the
// integrated layout family that reaches it is at the end of this file.

#include "config.h"

#include <WebCore/InlineRendererStageState.h>
#include "LayoutIntegrationLineLayout.h"
#include "RenderBlockFlowInlines.h"
#include "RenderObjectInlines.h"
#include "RenderText.h"
#include "RenderTreeBuilder.h"
#include <WebCore/TreeBuilderStageClients.h>
#include <wtf/RefCounted.h>

namespace WebCore {

static void invalidateLineLayout(RenderObject& renderer, IsRemoval isRemoval)
{
    CheckedPtr container = LayoutIntegration::LineLayout::blockContainer(renderer);
    if (!container)
        return;

    if (isRemoval == IsRemoval::Yes && !renderer.everHadLayout()) {
        // Certain mutations can make renderer to be removed before running layout. In such cases we don't have to try to
        // run invalidation only remove it from layout tree.
        // One exception is for RenderMarquee, which may have run preferred width computation without performing layout.
        if (auto* inlineLayout = container->inlineLayout())
            inlineLayout->removedFromTree(*renderer.parent(), renderer);
        return;
    }

    auto shouldInvalidateLineLayout = [&](auto& inlineLayout) {
        // Text that has never had a layout service cannot join existing lines: a box made for it now
        // would miss its later edits and the layout work it still owes. The block rebuilds its lines
        // in the next layout instead.
        if (isRemoval == IsRemoval::No && is<RenderText>(renderer) && layoutServiceNeverInstalled(renderer))
            return true;
        if (LayoutIntegration::LineLayout::shouldInvalidateLineLayoutAfterTreeMutation(*container, renderer, inlineLayout, isRemoval == IsRemoval::Yes))
            return true;
        if (isRemoval == IsRemoval::Yes)
            return !inlineLayout.removedFromTree(*renderer.parent(), renderer);
        return !inlineLayout.insertedIntoTree(*renderer.parent(), renderer);
    };
    if (auto* inlineLayout = container->inlineLayout(); inlineLayout && shouldInvalidateLineLayout(*inlineLayout))
        container->invalidateLineLayout(RenderBlockFlow::InvalidationReason::InsertionOrRemoval);
}

// The integrated layout family of the render tree builder: the operation runs the original body.
class IntegratedRenderTreeBuilderLayout final : public RenderTreeBuilderLayoutClient, public RefCounted<IntegratedRenderTreeBuilderLayout> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the callers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    void invalidateLineLayoutAfterTreeMutation(RenderObject& renderer, IsRemoval isRemoval) final { invalidateLineLayout(renderer, isRemoval); }
};

void installRenderTreeBuilderLayoutFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderTreeBuilderLayoutClient>(adoptRef(*new IntegratedRenderTreeBuilderLayout), RenderStageKind::Layout) == RenderStageStatus::Ok);
}

} // namespace WebCore
