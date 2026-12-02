// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include "LayoutAttachment.h"
#include "RenderObjectStageClients.h"
#include <optional>
namespace WebCore {
// No renderer ownership: handles revoke on service detach, attachments release
// through the layout owner's virtual destructor. The slot is cached once.
struct RenderObjectStageState {
    RefPtr<LayoutAttachment> layoutAttachment;
    std::optional<RenderStageFamilyHandle<RenderObjectLayoutClient>> layout;
    std::optional<RenderStageFamilyHandle<RenderObjectPaintClient>> paint;
    void bind(RenderStageServices& services)
    {
        layout.emplace(services.family<RenderObjectLayoutClient>());
        paint.emplace(services.family<RenderObjectPaintClient>());
    }
};
} // namespace WebCore
