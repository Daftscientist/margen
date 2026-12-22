/*
 * Copyright (C) 2022 Apple Inc. All rights reserved.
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

#pragma once

// G5 modern (L3, rendertree): which display boxes belong to the layer being walked.
//
// A walk over the display boxes of a block, front to back or back to front, visits the boxes of
// inline boxes that have their own self-painting layer too. LayerPaintScope tells the walk which boxes
// to take: only those inside the inline box whose layer is being walked, or, when walking the block
// itself, none that are inside an inline box with a self-painting layer. Hit testing
// (LineLayout::hitTest) and painting (InlineContentPainter) walk the same boxes, so both use it.
//
// The class moved here unchanged from LayoutIntegrationInlineContentPainter.{h,cpp}: it reads only the
// line model and the box tree, and with it in the painter's files hit testing needed the painter.

namespace WebCore {

class RenderInline;

namespace InlineDisplay {
struct Box;
};

namespace Layout {
class ElementBox;
};

namespace LayoutIntegration {

class LayerPaintScope {
public:
    LayerPaintScope(const RenderInline* inlineBoxWithLayer);
    bool testIsIncludesAndUpdate(const InlineDisplay::Box&);

private:
    const Layout::ElementBox* const m_inlineBoxWithLayer;
    const Layout::ElementBox* m_currentExcludedInlineBox { nullptr };
};

}
}
