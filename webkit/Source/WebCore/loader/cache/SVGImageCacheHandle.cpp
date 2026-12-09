// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "SVGImageCacheHandle.h"

#include <atomic>

namespace WebCore {

static std::atomic<SVGImageCacheHandle::Factory> svgImageCacheFactory { nullptr };

void SVGImageCacheHandle::setFactory(Factory factory)
{
    svgImageCacheFactory.store(factory, std::memory_order_release);
}

std::unique_ptr<SVGImageCacheHandle> SVGImageCacheHandle::create(Image& image)
{
    auto factory = svgImageCacheFactory.load(std::memory_order_acquire);
    return factory ? factory(image) : nullptr;
}

} // namespace WebCore
