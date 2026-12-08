// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include "LayoutAttachment.h"
#include "RenderStageServices.h"
#include <optional>
#include <wtf/FastMalloc.h>
#include <wtf/RefPtr.h>
#include <wtf/WeakPtr.h>
namespace WebCore {
namespace Layout { class Box; }
class RenderObjectLayoutClient;
class RenderObjectPaintClient;
// No renderer ownership: handles revoke on service detach, attachments release
// through the layout owner's virtual destructor. The slot is cached once.
// This header is light on purpose: RenderObject.h includes it so that the hot
// layoutBox() read is two inline loads (renderer -> state -> box), with no call.
struct RenderObjectStageState {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(RenderObjectStageState);
    // Read cache for RenderObject::layoutBox(). Written only together with
    // layoutAttachment (set/clear/detach in the boxlayout TU); never owning.
    Layout::Box* layoutBox { nullptr };
    RefPtr<LayoutAttachment> layoutAttachment;
    // The services that hold layoutAttachment. Lets clearLayoutBox() reach the
    // registry while the renderer is already unregistered (detach callbacks).
    WeakPtr<RenderStageServices> layoutServices;
    std::optional<RenderStageFamilyHandle<RenderObjectLayoutClient>> layout;
    std::optional<RenderStageFamilyHandle<RenderObjectPaintClient>> paint;
    void bind(RenderStageServices&); // Defined with the typed clients in RenderObject.cpp.
};
} // namespace WebCore
