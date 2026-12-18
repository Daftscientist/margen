/*
 * Copyright (C) 2021 Apple Inc. All rights reserved.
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

#pragma once

#include <WebCore/LayoutRect.h>
#include <WebCore/Styleable.h>
#include <WebCore/WebAnimationTypes.h>

namespace WebCore {

namespace Style {
struct ResolutionContext;
}

// Animation scheduling, list management and style-originated animation updates for a Styleable. Styleable (cssstyle)
// keeps only identity and the element's animation-state accessors; the operations that create, update, cancel and
// query animations, transitions and named timelines live here, in the animation runtime, above style. Document
// timeline state is reached through DocumentAnimationExtension. The bodies came unchanged from Styleable.cpp. The style
// tree resolver (stylecompose) calls these while it resolves style, and without it the animation layer does
// (DocumentAnimationLayer::animateRendererFreeStyle).
class StyleAnimationCoordinator {
public:
    static std::unique_ptr<Style::ComputedStyle> computeAnimatedStyle(const Styleable& styleable);
    static bool computeAnimationExtent(const Styleable& styleable, LayoutRect& bounds);
    static bool isRunningAcceleratedAnimationOfProperty(const Styleable& styleable, CSSPropertyID property);
    static bool isRunningAcceleratedTransformRelatedAnimation(const Styleable& styleable);
    static bool hasRunningAcceleratedAnimations(const Styleable& styleable);
    static void animationWasAdded(const Styleable& styleable, WebAnimation& animation);
    static void removeStyleOriginatedAnimationFromListsForOwningElement(const Styleable& styleable, WebAnimation& animation);
    static void animationWasRemoved(const Styleable& styleable, WebAnimation& animation);
    static void elementWasRemoved(const Styleable& styleable);
    static OptionSet<AnimationImpact> applyKeyframeEffects(const Styleable& styleable, Style::ComputedStyle& targetStyle, HashSet<AnimatableCSSProperty>& affectedProperties, const Style::ComputedStyle* previousLastStyleChangeEventStyle, const Style::ResolutionContext& resolutionContext);
    static void cancelStyleOriginatedAnimations(const Styleable& styleable);
    static void cancelStyleOriginatedAnimations(const Styleable& styleable, const WeakStyleOriginatedAnimations& animationsToCancelSilently);
    static bool animationListContainsNewlyValidAnimation(const Styleable& styleable, const Style::Animations& animations);
    static void updateCSSAnimations(const Styleable& styleable, const Style::ComputedStyle* currentStyle, const Style::ComputedStyle& newStyle, const Style::ResolutionContext& resolutionContext, WeakStyleOriginatedAnimations& newStyleOriginatedAnimations, Style::IsInDisplayNoneTree isInDisplayNoneTree);
    static void updateCSSTransitions(const Styleable& styleable, const Style::ComputedStyle& currentStyle, const Style::ComputedStyle& newStyle, WeakStyleOriginatedAnimations& newStyleOriginatedAnimations);
    static void updateCSSScrollTimelines(const Styleable& styleable, const Style::ComputedStyle* currentStyle, const Style::ComputedStyle& afterChangeStyle);
    static void updateCSSViewTimelines(const Styleable& styleable, const Style::ComputedStyle* currentStyle, const Style::ComputedStyle& afterChangeStyle);
};

} // namespace WebCore
