// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 C1 and C2. The typed stage handles of the control renderers of one services context.
//
// The handles are shared by every control renderer of the context: a renderer resolves its services (the
// registry the base layer keeps) and takes the bundle of those services, so the renderers keep their
// size and no renderer allocates or removes anything when it first executes an operation or is destroyed.
// Each handle is a weak context plus a stable family slot, revoked when the owning service detaches; a
// renderer that is bound to another context resolves that context's bundle on its next request.
// Defined and held in RenderControlStages.cpp.

#include "RenderStageServices.h"
#include <wtf/FastMalloc.h>
#include <wtf/WeakPtr.h>

namespace WebCore {

class NativeControlLayoutClient;
class NativeControlPaintClient;
class TextControlLayoutClient;

struct ControlStageBundle {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(ControlStageBundle);
    explicit ControlStageBundle(RenderStageServices&); // Defined with the typed clients in RenderControlStages.cpp.
    WeakPtr<RenderStageServices> context;
    RenderStageFamilyHandle<NativeControlLayoutClient> nativeLayout;
    RenderStageFamilyHandle<NativeControlPaintClient> nativePaint;
    RenderStageFamilyHandle<TextControlLayoutClient> textLayout;
};

// The family of the renderer's context. Executing a family operation without its service stops with a
// capability assertion: a required layout or paint operation is never replaced by a silent default. None
// of the tree half's own operations (creating, editing, traversing and destroying control renderers)
// calls one of them.
NativeControlLayoutClient& nativeControlLayoutClient(const RenderObject&);
NativeControlPaintClient& nativeControlPaintClient(const RenderObject&);
TextControlLayoutClient& textControlLayoutClient(const RenderObject&);

} // namespace WebCore
