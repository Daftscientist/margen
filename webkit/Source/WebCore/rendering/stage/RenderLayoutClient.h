// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include "RenderStageServices.h"
#include "LayoutUnit.h"
#include <utility>
namespace WebCore {
class RenderBox;
class RenderElement;
class RenderLayoutClient : public RenderStageClient {
public:
    virtual void layout(RenderElement&) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderBox&) const = 0;
    virtual RefPtr<LayoutAttachment> createAttachment(RenderObject&) = 0;
    virtual void willDetachRenderer(RenderObject&) = 0;
};
} // namespace WebCore
