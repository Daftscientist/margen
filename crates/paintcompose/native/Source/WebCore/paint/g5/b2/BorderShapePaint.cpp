/*
 * Copyright (C) 2024 Apple Inc. All rights reserved.
 * Copyright (C) 2026 Samuel Weinig <sam@webkit.org>
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1. Redistributions of source code must retain the above
 *    copyright notice, this list of conditions and the following
 *    disclaimer.
 * 2. Redistributions in binary form must reproduce the above
 *    copyright notice, this list of conditions and the following
 *    disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDER "AS IS" AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY,
 * OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR
 * TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF
 * THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

#include "config.h"
#include "BorderShape.h"
#include "FloatRoundedRect.h"
#include "GraphicsContext.h"
#include "Path.h"

namespace WebCore {
void BorderShape::clipToOuterShape(GraphicsContext& context, float deviceScaleFactor) const
{
    auto outerSnapped = m_borderRect.pixelSnappedRoundedRectForPainting(deviceScaleFactor);
    if (hasNonRoundCornerShape()) {
        context.clipPath(pathForOuterCornerShape(outerSnapped));
        return;
    }

    if (outerSnapped.hasNonZeroRadii())
        context.clipRoundedRect(outerSnapped);
    else
        context.clip(outerSnapped.rect());
}

void BorderShape::clipToInnerShape(GraphicsContext& context, float deviceScaleFactor) const
{
    auto outerSnapped = m_borderRect.pixelSnappedRoundedRectForPainting(deviceScaleFactor);
    auto innerSnapped = m_innerEdgeRect.pixelSnappedRoundedRectForPainting(deviceScaleFactor);
    if (hasNonRoundCornerShape()) {
        context.clipPath(pathForInnerCornerShape(outerSnapped, innerSnapped));
        return;
    }

    ASSERT(innerSnapped.isRenderable());
    if (innerSnapped.hasNonZeroRadii())
        context.clipRoundedRect(innerSnapped);
    else
        context.clip(innerSnapped.rect());
}

void BorderShape::clipOutOuterShape(GraphicsContext& context, float deviceScaleFactor) const
{
    auto outerSnapped = m_borderRect.pixelSnappedRoundedRectForPainting(deviceScaleFactor);
    if (outerSnapped.isEmpty())
        return;

    if (hasNonRoundCornerShape()) {
        context.clipOut(pathForOuterCornerShape(outerSnapped));
        return;
    }

    if (outerSnapped.hasNonZeroRadii())
        context.clipOutRoundedRect(outerSnapped);
    else
        context.clipOut(outerSnapped.rect());
}

void BorderShape::clipOutInnerShape(GraphicsContext& context, float deviceScaleFactor) const
{
    auto outerSnapped = m_borderRect.pixelSnappedRoundedRectForPainting(deviceScaleFactor);
    auto innerSnapped = m_innerEdgeRect.pixelSnappedRoundedRectForPainting(deviceScaleFactor);
    if (innerSnapped.isEmpty())
        return;

    if (hasNonRoundCornerShape()) {
        context.clipOut(pathForInnerCornerShape(outerSnapped, innerSnapped));
        return;
    }

    if (innerSnapped.hasNonZeroRadii())
        context.clipOutRoundedRect(innerSnapped);
    else
        context.clipOut(innerSnapped.rect());
}

void BorderShape::fillOuterShape(GraphicsContext& context, const Color& color, float deviceScaleFactor) const
{
    auto outerSnapped = m_borderRect.pixelSnappedRoundedRectForPainting(deviceScaleFactor);
    if (hasNonRoundCornerShape()) {
        context.setFillColor(color);
        context.fillPath(pathForOuterCornerShape(outerSnapped));
        return;
    }

    if (outerSnapped.hasNonZeroRadii())
        context.fillRoundedRect(outerSnapped, color);
    else
        context.fillRect(outerSnapped.rect(), color);
}

void BorderShape::fillInnerShape(GraphicsContext& context, const Color& color, float deviceScaleFactor) const
{
    auto outerSnapped = m_borderRect.pixelSnappedRoundedRectForPainting(deviceScaleFactor);
    auto innerSnapped = m_innerEdgeRect.pixelSnappedRoundedRectForPainting(deviceScaleFactor);
    if (hasNonRoundCornerShape()) {
        context.setFillColor(color);
        context.fillPath(pathForInnerCornerShape(outerSnapped, innerSnapped));
        return;
    }

    ASSERT(innerSnapped.isRenderable());
    if (innerSnapped.hasNonZeroRadii())
        context.fillRoundedRect(innerSnapped, color);
    else
        context.fillRect(innerSnapped.rect(), color);
}

void BorderShape::fillRectWithInnerHoleShape(GraphicsContext& context, const LayoutRect& outerRect, const Color& color, float deviceScaleFactor) const
{
    auto outerSnapped = snapRectToDevicePixels(outerRect, deviceScaleFactor);

    if (hasNonRoundCornerShape()) {
        Path path;
        path.addRect(outerSnapped);
        addInnerShapeToPath(path, deviceScaleFactor);
        context.setFillColor(color);
        context.fillPath(path);
        return;
    }

    auto innerSnapped = snappedInnerEdgeRectForPainting(deviceScaleFactor);
    ASSERT(innerSnapped.isRenderable());
    context.fillRectWithRoundedHole(outerSnapped, innerSnapped, color);
}

} // namespace WebCore
