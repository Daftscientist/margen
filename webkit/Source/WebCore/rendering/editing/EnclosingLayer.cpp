/*
 * Copyright (C) 2004-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2015 Google Inc. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE. 
 */

#include "config.h"
#include "EnclosingLayer.h"

#include "Editing.h"
#include "EditingInlines.h"
#include "ElementInlines.h"
#include "GraphicsLayer.h"
#include "ImageOverlay.h"
#include "RenderLayer.h"
#include "RenderLayerBacking.h"
#include "RenderObjectInlines.h"
#include "ShadowRoot.h"
#include "SimpleRange.h"

namespace WebCore {

EnclosingLayerInfomation computeEnclosingLayer(const SimpleRange& range)
{
    auto [start, end] = positionsForRange(range);

    if (start.isOrphan() || end.isOrphan())
        return { };

    if (!isEditablePosition(start) && range.collapsed())
        return { };

    auto findEnclosingLayer = [](const Position& position) -> RenderLayer* {
        auto* container = position.containerNode();
        if (!container)
            return nullptr;

        auto* renderer = container->renderer();
        if (!renderer)
            return nullptr;

        return renderer->enclosingLayer();
    };

    auto [startLayer, endLayer] = [&] -> std::pair<CheckedPtr<RenderLayer>, CheckedPtr<RenderLayer>> {
        if (RefPtr container = start.containerNode(); container && ImageOverlay::isInsideOverlay(*container)) {
            RefPtr host = container->shadowHost();
            if (!host) {
                ASSERT_NOT_REACHED();
                return { };
            }

            CheckedPtr renderer = host->renderer();
            if (!renderer)
                return { };

            CheckedPtr enclosingLayer = renderer->enclosingLayer();
            return { enclosingLayer, enclosingLayer };
        }

        return { findEnclosingLayer(start), findEnclosingLayer(end) };
    }();

    if (!startLayer)
        return { };

    if (!endLayer)
        return { };

    for (CheckedPtr layer = startLayer->commonAncestorWithLayer(*endLayer); layer; layer = layer->enclosingContainingBlockLayer(CrossFrameBoundaries::Yes)) {
        if (!layer->isComposited())
            continue;

        RefPtr graphicsLayer = [layer] -> RefPtr<GraphicsLayer> {
            auto* backing = layer->backing();
            if (auto* scrolledContentsLayer = backing->scrolledContentsLayer())
                return scrolledContentsLayer;

            if (auto* foregroundLayer = backing->foregroundLayer())
                return foregroundLayer;

            if (backing->isFrameLayerWithTiledBacking())
                return backing->parentForSublayers();

            return backing->graphicsLayer();
        }();

        if (!graphicsLayer)
            continue;

        auto identifier = graphicsLayer->layerIDIgnoringStructuralLayer();
        if (!identifier)
            continue;

        return { WTF::move(startLayer), WTF::move(endLayer), WTF::move(layer), WTF::move(graphicsLayer), WTF::move(identifier) };
    }
    return { };
}

} // namespace WebCore
