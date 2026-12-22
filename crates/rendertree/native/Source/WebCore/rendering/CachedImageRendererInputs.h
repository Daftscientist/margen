// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include "CachedImage.h"
#include "RenderElement.h"

namespace WebCore {

// What this renderer contributes to the size of a cached image (CachedImage::RendererInputs): the orientation its style
// asks for and itself as the image's client. A null renderer contributes the defaults.
inline CachedImage::RendererInputs cachedImageRendererInputs(const RenderElement* renderer)
{
    if (!renderer)
        return { };
    return { renderer->imageOrientation(), &renderer->cachedImageClient() };
}

} // namespace WebCore
