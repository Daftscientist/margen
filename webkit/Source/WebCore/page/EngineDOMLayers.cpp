// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "EngineDOMLayers.h"

#include "DOMLayerRegistry.h"
#include "RenderEditingNotifications.h"
#include <mutex>

namespace WebCore {

// G3 D1/O6: the integrated engine registers every upper layer with the DOM once, explicitly (no static
// initialisers). Called from Page::Page; PageRuntimeServicesProvider::registerOnce() adds the second call
// for documents created before any Page once G1 Z-C has merged.
void registerEngineDOMLayers()
{
    static std::once_flag onceFlag;
    std::call_once(onceFlag, [] {
        registerStyleLayer();
        registerRenderLayer();
        registerAnimationLayer();
        registerMarkupLayer();
        registerSVGNamespace();
        registerEditorRenderNotifications();
    });
}

} // namespace WebCore
