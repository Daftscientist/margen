/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 * Copyright (C) 2003-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2014 Google Inc. All rights reserved.
 * Copyright (C) 2025 Samuel Weinig <sam@webkit.org>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 */

#include "config.h"
#include "RenderInline.h"

#include "LayoutIntegrationLineLayout.h"
#include "RenderCombineText.h"
#include "RenderObjectInlines.h"
#include <WebCore/InlineRendererStageClients.h>
#include <wtf/RefCounted.h>

namespace WebCore {

void RenderInline::paintImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    if (auto* lineLayout = LayoutIntegration::LineLayout::containing(*this))
        lineLayout->paint(paintInfo, paintOffset, this);
}

class IntegratedInlineRendererPaint final : public InlineRendererPaintClient, public RefCounted<IntegratedInlineRendererPaint> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The family holds no per-renderer state.
    void willDetachRenderer(RenderObject&) final { }

    void paint(RenderInline& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintImplementation(paintInfo, paintOffset); }
    std::optional<FloatPoint> computeTextOrigin(const RenderCombineText& renderer, const FloatRect& boxRect) final { return renderer.computeTextOriginImplementation(boxRect); }
};

void installInlineRendererPaintFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<InlineRendererPaintClient>(adoptRef(*new IntegratedInlineRendererPaint), RenderStageKind::Paint) == RenderStageStatus::Ok);
}

} // namespace WebCore
