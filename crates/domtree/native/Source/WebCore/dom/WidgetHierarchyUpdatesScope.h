// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/DOMLayerRegistry.h>
#include <WebCore/DOMRenderLayer.h>

namespace WebCore {

// G3 N1 (P0b): the DOM-level WidgetHierarchyUpdatesSuspensionScope (rendering/RenderWidget.h). While a scope is open,
// widgets (frame views of subframes) that would be re-parented by a tree mutation are collected and moved when the
// outermost scope closes. dom code that mutates the tree opens one of these instead of the render class; the render
// layer counts them in the same counter as its own scopes. With no render layer there are no widgets.
class WidgetHierarchyUpdatesScope {
public:
    WidgetHierarchyUpdatesScope() { DOMLayerRegistry::render().suspendWidgetHierarchyUpdates(); }
    ~WidgetHierarchyUpdatesScope() { DOMLayerRegistry::render().resumeWidgetHierarchyUpdates(); }

    WidgetHierarchyUpdatesScope(const WidgetHierarchyUpdatesScope&) = delete;
    WidgetHierarchyUpdatesScope& operator=(const WidgetHierarchyUpdatesScope&) = delete;
};

} // namespace WebCore
