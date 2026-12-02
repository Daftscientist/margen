// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include "RenderStageServices.h"
namespace WebCore {
class LayoutPoint;
struct PaintInfo;
class RenderElement;
class RenderPaintClient : public RenderStageClient {
public:
    virtual void paint(RenderElement&, PaintInfo&, const LayoutPoint&) = 0;
    virtual void willDetachRenderer(RenderObject&) = 0;
};
} // namespace WebCore
