/*
 * Copyright (C) 2024 Apple Inc. All rights reserved.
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

#include "config.h"
#include "RenderViewTransitionCapture.h"

#include "GraphicsContext.h"
#include "ImageBuffer.h"
#include "ImageQualityController.h"
#include "PaintInfo.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderObjectInlines.h"
#include "StyleObjectViewBox.h"

namespace WebCore {

void RenderViewTransitionCapture::paintReplacedImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    auto& context = paintInfo.context();
    if (context.detectingContentfulPaint())
        return;

    RefPtr snapshot = m_snapshot;
    if (!snapshot)
        return;
    Ref image = snapshot->imageBuffer();

    LayoutRect replacedContentRect = this->replacedContentRect();
    replacedContentRect.moveBy(paintOffset);

    auto viewBox = resolvedObjectViewBox(FloatSize(intrinsicSize()));

    // dstRect: where to draw on screen.
    // srcRect: which portion of the snapshot to draw (defaults to the full image).
    FloatRect dstRect = m_localOverflowRect;
    FloatRect srcRect = FloatRect { { }, FloatSize(image->logicalSize()) };

    if (viewBox) {
        if (hasNonVisibleOverflow()) {
            // Clipped (e.g. contain: paint): map only the view-box region onto replacedContentRect.
            dstRect = FloatRect(replacedContentRect);
            srcRect = FloatRect(*viewBox);
        } else {
            // Overflow-visible: scale the full image so the view-box region maps onto replacedContentRect.
            dstRect = snapRectToDevicePixels(computePaintRectForObjectViewBox(replacedContentRect), document().deviceScaleFactor());
        }
    }

    InterpolationQualityMaintainer interpolationMaintainer(context, ImageQualityController::interpolationQualityFromStyle(style()));
    context.drawImageBuffer(image, dstRect, srcRect, { context.compositeOperation() });
}

} // namespace WebCore
