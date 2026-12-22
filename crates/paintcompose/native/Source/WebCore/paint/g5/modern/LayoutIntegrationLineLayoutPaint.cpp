/*
 * Copyright (C) 2019 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

// LineLayout's paint half (G5 modern, L3): the drawing entry of LayoutIntegration::LineLayout.
//
// LineLayout::paint is the original body, moved unchanged out of layout/integration/inline/LayoutIntegrationLineLayout.cpp so
// that neither the tree half nor the layout half of the line layout contains painting. Its callers are paint code only
// (RenderBlockFlow's and RenderInline's paint halves, paint/g5/b4/ and paint/g5/i1/), so it keeps its name and needs no
// forwarder.

#include "config.h"
#include "LayoutIntegrationLineLayout.h"

#include "InlineDisplayBoxInlines.h"
#include "LayoutIntegrationInlineContent.h"
#include "LayoutIntegrationInlineContentPainter.h"
#include "PaintInfo.h"
#include "RenderBlockFlow.h"
#include "RenderInline.h"

namespace WebCore {
namespace LayoutIntegration {

void LineLayout::paint(PaintInfo& paintInfo, const LayoutPoint& paintOffset, const RenderInline* layerRenderer)
{
    if (!m_inlineContent)
        return;

    if (isContentConsideredStale()) {
        ASSERT_NOT_REACHED();
        return;
    }

    auto shouldPaintForPhase = [&] {
        switch (paintInfo.phase) {
        case PaintPhase::Accessibility:
        case PaintPhase::Foreground:
        case PaintPhase::EventRegion:
        case PaintPhase::TextClip:
        case PaintPhase::Mask:
        case PaintPhase::Selection:
        case PaintPhase::Outline:
        case PaintPhase::ChildOutlines:
        case PaintPhase::SelfOutline:
            return true;
        case PaintPhase::ChildBlockBackground:
        case PaintPhase::ChildBlockBackgrounds:
        case PaintPhase::Float:
            // These phases are only needed in blocks-in-inline case.
            return m_inlineContent->hasBlockLevelBoxes();
        default:
            return false;
        }
    };
    if (!shouldPaintForPhase())
        return;

    if (!m_inlineContent->hasPaintedInlineLevelBoxes()) {
        if (!m_inlineContent->hasBlockLevelBoxes())
            return;
        if (!layerRenderer) {
            // Shortcut block-only painting.
            flow().paintBlockLevelContentInInline(paintInfo, paintOffset);
            return;
        }
    }

    InlineContentPainter { paintInfo, paintOffset, layerRenderer, *m_inlineContent, flow() }.paint();
}

} // namespace LayoutIntegration
} // namespace WebCore
