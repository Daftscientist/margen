// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// G4 D7: inputs for renderer-aware (used value) CSSOM serialization. The lower
// ComputedStyleSerializer never forces layout; stylecompose's StyleUsedValueExtractor
// keeps today's update-style/layout policy and supplies these copied geometries (P5).

#include <WebCore/FloatRect.h>
#include <WebCore/LayoutRect.h>
#include <WebCore/RectEdges.h>
#include "StyleRenderInputs.h"
#include <wtf/Vector.h>

namespace WebCore { enum CSSPropertyID : uint16_t; }
namespace WebCore::Style {

struct StyleUsedValueInputs {
    CSSPropertyID property { };
    const ComputedStyle* existingStyle { nullptr };
    const ComputedStyle* animatedStyle { nullptr };
    bool requiresStyleUpdate { false };
    bool requiresLayout { false };
    bool layoutIsCurrent { false };
    std::optional<WebCore::LayoutRect> physicalBox;
    std::optional<WebCore::LayoutSize> logicalBox;
    std::optional<WebCore::RectEdges<WebCore::LayoutUnit>> margin;
    std::optional<WebCore::RectEdges<WebCore::LayoutUnit>> padding;
    Vector<WebCore::LayoutUnit> columnTracks;
    Vector<WebCore::LayoutUnit> rowTracks;
    TransformReferenceInputs transform;
    std::optional<WebCore::FloatRect> svgNonBoxGeometry;
    float absoluteZoom { 1 };
};

} // namespace WebCore::Style
