// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// G4 D8: interpolation facts replacing Interpolation::Client::renderer(). Arithmetic,
// discrete fallback and accumulation stay in style; renderer mapping and animation/
// timeline execution move to stylecompose (P9) through G3's animation extension.

#include <WebCore/LayoutSize.h>
#include "StyleRenderInputs.h"
#include <wtf/HashSet.h>
#include <wtf/OptionSet.h>

namespace WebCore {
enum CSSPropertyID : uint16_t;
enum class AnimationImpact : uint8_t; // animation/WebAnimationTypes.h
}
namespace WebCore::Style {

struct StyleAnimationInputs {
    // nullopt preserves Interpolation::Client's existing no-renderer (empty size) branch.
    // P0b (G4 P9): LayoutSize, the type RenderBox::borderBoxSize() produced for the old Client::renderer() read.
    std::optional<WebCore::LayoutSize> referenceBoxSize;
    const ComputedStyle* currentStyle { nullptr };
    std::optional<unsigned> transformFunctionListPrefix;
    float zoom { 1 };
    float deviceScaleFactor { 1 };
    HashSet<CSSPropertyID> sampledProperties;
    OptionSet<AnimationImpact> impact;
    bool acceleratedAnimationsEnabled { false };
};

} // namespace WebCore::Style
