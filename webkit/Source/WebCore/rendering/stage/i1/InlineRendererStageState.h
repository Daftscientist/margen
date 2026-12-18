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
class RenderText;

struct InlineRendererStageBundle {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(InlineRendererStageBundle);
    explicit InlineRendererStageBundle(RenderStageServices&); // Defined with the typed clients in RenderInline.cpp.
    WeakPtr<RenderStageServices> context;
    RenderStageFamilyHandle<InlineRendererLayoutClient> layout;
    RenderStageFamilyHandle<InlineRendererPaintClient> paint;
};

bool shouldDeferTextMeasurement(const RenderObject&);
bool takePendingTextMeasurement(const RenderText&);
InlineRendererLayoutClient& inlineRendererLayoutClient(const RenderObject&);
InlineRendererPaintClient& inlineRendererPaintClient(const RenderObject&);

} // namespace WebCore
