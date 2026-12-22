// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include <wtf/RefPtr.h>
namespace WebCore {
class GraphicsLayer;
struct ScrollingNodeLayers {
        RefPtr<GraphicsLayer> layer { nullptr };
        RefPtr<GraphicsLayer> scrollContainerLayer { nullptr };
        RefPtr<GraphicsLayer> scrolledContentsLayer { nullptr };
        RefPtr<GraphicsLayer> counterScrollingLayer { nullptr };
        RefPtr<GraphicsLayer> insetClipLayer { nullptr };
        RefPtr<GraphicsLayer> rootContentsLayer { nullptr };
        RefPtr<GraphicsLayer> horizontalScrollbarLayer { nullptr };
        RefPtr<GraphicsLayer> verticalScrollbarLayer { nullptr };
        RefPtr<GraphicsLayer> viewportAnchorLayer { nullptr };
    };
}
