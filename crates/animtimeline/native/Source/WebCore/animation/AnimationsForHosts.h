// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "KeyframeAnimationOptions.h"
#include "KeyframeEffect.h"
#include "OptionalEffectTiming.h"
#include "WebAnimation.h"

namespace WebCore {

// Members of the Web Animations API that WebKit writes in its script bindings, for a host without a script engine (the C
// interface, margen/web_animations.h). The keyframes arrive already taken apart; see KeyframeEffect::HostKeyframe.
struct AnimationsForHosts {
    // element.animate(keyframes, options)
    static ExceptionOr<Ref<WebAnimation>> animate(Element&, Vector<KeyframeEffect::HostKeyframe>&&, Variant<double, KeyframeAnimationOptions>&&);

    // effect.updateTiming(timing) and effect.setKeyframes(keyframes). A script has a current page whose document parses the
    // easing and the values. A host has none, so the effect's own document does.
    static ExceptionOr<void> updateTiming(AnimationEffect&, OptionalEffectTiming&&);
    static ExceptionOr<void> setKeyframes(KeyframeEffect&, Vector<KeyframeEffect::HostKeyframe>&&);

    // animation.rangeStart and rangeEnd as CSS text ("normal", "entry 25%"). A script gets a CSS Typed OM object.
    static String rangeStart(WebAnimation&);
    static ExceptionOr<void> setRangeStart(WebAnimation&, String&&);
    static String rangeEnd(WebAnimation&);
    static ExceptionOr<void> setRangeEnd(WebAnimation&, String&&);
};

} // namespace WebCore
