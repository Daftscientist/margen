/*
 * Copyright (C) 2011 Google Inc. All rights reserved.
 * Copyright (C) 2025 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
 *
 *     * Redistributions of source code must retain the above copyright
 * notice, this list of conditions and the following disclaimer.
 *     * Redistributions in binary form must reproduce the above
 * copyright notice, this list of conditions and the following disclaimer
 * in the documentation and/or other materials provided with the
 * distribution.
 *     * Neither the name of Google Inc. nor the names of its
 * contributors may be used to endorse or promote products derived from
 * this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 * A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

// RenderFlexibleBox's paint half (G5 F): painting the flex items in order-modified document order. This
// is the RenderFlexibleBox member definition moved here unchanged from rendering/RenderFlexibleBox.cpp;
// RenderFlexibleBox.cpp forwards to it through IntegratedRenderFlexibleBoxPaint (end of file), where it
// is RenderFlexibleBox::paintChildrenImplementation.

#include "config.h"
#include "RenderFlexibleBox.h"

#include "PaintInfo.h"
#include "RenderBlockInlines.h"
#include "RenderBoxInlines.h"
#include "RenderObjectInlines.h"
#include <WebCore/RenderFlexibleBoxStageClients.h>

namespace WebCore {

void RenderFlexibleBox::paintChildrenImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset, PaintInfo& paintInfoForFlexItem, bool usePrintRect)
{
    for (auto& renderer : m_flexItems) {
        CheckedPtr flexItem = renderer.get();
        if (flexItem && !paintChild(*flexItem, paintInfo, paintOffset, paintInfoForFlexItem, usePrintRect, PaintAsInlineBlock))
            return;
    }
}

class IntegratedRenderFlexibleBoxPaint final : public RenderFlexibleBoxPaintClient, public RefCounted<IntegratedRenderFlexibleBoxPaint> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the renderers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    void paintChildren(RenderFlexibleBox& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset, PaintInfo& paintInfoForFlexItem, bool usePrintRect) final { renderer.paintChildrenImplementation(paintInfo, paintOffset, paintInfoForFlexItem, usePrintRect); }
};

void installRenderFlexibleBoxPaintFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderFlexibleBoxPaintClient>(adoptRef(*new IntegratedRenderFlexibleBoxPaint), RenderStageKind::Paint) == RenderStageStatus::Ok);
}

} // namespace WebCore
