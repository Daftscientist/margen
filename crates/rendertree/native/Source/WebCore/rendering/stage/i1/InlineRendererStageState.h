// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 I1. All inline renderers in a services context share these handles.
// A renderer resolves its current context on each call. Detaching a service
// revokes its handle without changing the renderer or the line-box lists.

#include "RenderStageServices.h"
#include <wtf/FastMalloc.h>
#include <wtf/WeakPtr.h>

namespace WebCore {

class InlineRendererLayoutClient;
class InlineRendererPaintClient;

struct InlineRendererStageBundle {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(InlineRendererStageBundle);
    explicit InlineRendererStageBundle(RenderStageServices&); // Defined with the typed clients in RenderInline.cpp.
    WeakPtr<RenderStageServices> context;
    RenderStageFamilyHandle<InlineRendererLayoutClient> layout;
    RenderStageFamilyHandle<InlineRendererPaintClient> paint;
};

// True while the renderer's context has never had a layout service: a tree that is only built and
// edited. Text then records the layout work it owes instead of asking for it, and no block has lines.
// False once a layout service was installed, also after it was detached: from then on layout keeps
// state in the renderers, and an operation that needs it without the service stops.
bool layoutServiceNeverInstalled(const RenderObject&);
InlineRendererLayoutClient& inlineRendererLayoutClient(const RenderObject&);
InlineRendererPaintClient& inlineRendererPaintClient(const RenderObject&);

} // namespace WebCore
