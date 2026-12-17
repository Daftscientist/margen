// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// G4 D6: renderer-free image client identity and sizing/context facts. Style keeps
// descriptors, loading and selection; stylecompose's StyleImageRenderer realizes,
// filters and draws (P8). Cached resource ownership stays in resload (CSSResourceSlot).

#include <WebCore/Color.h>
#include <WebCore/FloatSize.h>
#include <WebCore/StyleImageClient.h>
#include "StyleRenderInputs.h"
#include <wtf/URL.h>

namespace WebCore::Style {

enum class StyleImageSizeRequest : bool { Intrinsic, Used };

struct StyleSVGImageContext {
    std::optional<WebCore::FloatSize> viewportSize;
    std::optional<WebCore::FloatSize> intrinsicSize;
    WebCore::Color currentColor;
    float zoom { 1 };
};

struct StyleImageInputs {
    std::optional<StyleImageClientIdentifier> client;
    const ComputedStyle* style { nullptr };
    const ComputedStyle* firstLineStyle { nullptr };
    WebCore::Color currentColor;
    StyleImageSizeRequest sizeRequest { StyleImageSizeRequest::Intrinsic };
    std::optional<WebCore::FloatSize> intrinsicSize;
    std::optional<WebCore::FloatSize> resourceSize;
    std::optional<WebCore::FloatSize> containerSize;
    float scaleFactor { 1 };
    WTF::URL url;
    std::optional<StyleSVGImageContext> svgContext;
};

} // namespace WebCore::Style
