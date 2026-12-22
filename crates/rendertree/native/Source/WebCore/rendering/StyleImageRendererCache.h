// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// What StyleImageRenderer remembers on a style image between uses. Only its two halves include this: the tree half
// (StyleImageRenderer.cpp) reads the container size and whether the URL names an SVG resource; the paint half
// (paint/g5/e/StyleImageRendererPaint.cpp) keeps the generated images it made, for a few seconds each.

#include "FloatSizeHash.h"
#include "StageOwnedPtr.h"
#include "StyleImage.h"
#include "StyleImageRenderer.h"
#include "Timer.h"
#include <wtf/HashMap.h>

namespace WebCore {

struct StyleImageRenderer::Cache final : Style::StyleImageAttachment {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(Cache);
public:
    explicit Cache(const Style::Image& descriptor) : descriptor(descriptor) { }
    const Style::Image& descriptor;
    struct Entry {
        WTF_DEPRECATED_MAKE_FAST_ALLOCATED(Entry);
    public:
        Entry(Cache& owner, FloatSize size, StageOwnedPtr<GeneratedImage>&& image)
            : image(WTF::move(image)), timer([&owner, size] { Ref protectedDescriptor = owner.descriptor; owner.images.remove(size); }, 3_s) { timer.restart(); }
        StageOwnedPtr<GeneratedImage> image;
        DeferrableOneShotTimer timer;
    };
    std::optional<bool> isRenderSVGResource;
    FloatSize containerSize;
    HashMap<FloatSize, std::unique_ptr<Entry>> images;
};

} // namespace WebCore
