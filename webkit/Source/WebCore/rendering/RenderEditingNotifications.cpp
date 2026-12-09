// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "RenderEditingNotifications.h"

#include <wtf/NeverDestroyed.h>

namespace WebCore {

namespace {

class NullRenderEditingNotifications final : public RenderEditingNotifications {
public:
    void renderLayerDidScroll(Document&, const RenderLayer&) final { }
    void setWritingSuggestionRenderer(Document&, RenderInline&) final { }
};

RenderEditingNotifications* registeredNotifications;

} // namespace

RenderEditingNotifications& renderEditingNotifications()
{
    if (registeredNotifications) [[likely]]
        return *registeredNotifications;
    static NeverDestroyed<NullRenderEditingNotifications> null;
    return null.get();
}

void registerRenderEditingNotifications(RenderEditingNotifications& notifications)
{
    registeredNotifications = &notifications;
}

} // namespace WebCore
