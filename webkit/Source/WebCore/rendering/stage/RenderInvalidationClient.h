// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include "RenderStageServices.h"
namespace WebCore {
class LayoutRect;
class RenderInvalidationClient : public RenderStageClient {
public:
    virtual void rendererNeedsLayout(RenderObject&) = 0;
    virtual void rendererNeedsRepaint(RenderObject&, const LayoutRect&) = 0;
    virtual void invalidatePaintCache(const RenderObject&) = 0;
    virtual void willDetachRenderer(RenderObject&) = 0;
};
} // namespace WebCore
