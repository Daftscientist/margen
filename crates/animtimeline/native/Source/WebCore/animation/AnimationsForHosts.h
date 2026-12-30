// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "KeyframeAnimationOptions.h"
#include "KeyframeEffect.h"
#include "OptionalEffectTiming.h"
#include "WebAnimation.h"
#include "WebAnimationTime.h"

namespace WebCore {

class ViewTimeline;

// Members of the Web Animations API that WebKit writes in its script bindings, for a host without a script engine (the C
// interface, margen/web_animations.h). The keyframes arrive already taken apart; see KeyframeEffect::HostKeyframe.
struct AnimationsForHosts {
    // element.animate(keyframes, options)
    static ExceptionOr<Ref<WebAnimation>> animate(Element&, Vector<KeyframeEffect::HostKeyframe>&&, Variant<double, KeyframeAnimationOptions>&&);

    // effect.updateTiming(timing) and effect.setKeyframes(keyframes). A script has a current page whose document parses the
    // easing and the values. A host has none, so the effect's own document does.
    static ExceptionOr<void> updateTiming(AnimationEffect&, OptionalEffectTiming&&);
    static ExceptionOr<void> setKeyframes(KeyframeEffect&, Vector<KeyframeEffect::HostKeyframe>&&);

    // A time as a number of milliseconds, or as the CSS text of a percentage ("25%") on a scroll-driven timeline, where a script gets
    // a CSS Typed OM object. A text can also be a time with its unit ("1.5s"); one that is no time makes an invalid time, which the
    // animation refuses with a TypeError.
    using Time = Variant<double, String>;
    static Time toTime(const WebAnimationTime&);
    static WebAnimationTime fromTime(Time&&);

    // animation.startTime and currentTime
    static std::optional<WebAnimationTime> startTime(WebAnimation&);
    static ExceptionOr<void> setStartTime(WebAnimation&, std::optional<Time>&&);
    static std::optional<WebAnimationTime> currentTime(WebAnimation&);
    static ExceptionOr<void> setCurrentTime(WebAnimation&, std::optional<Time>&&);

    // timeline.startOffset and endOffset of a view timeline in pixels, or nothing while the timeline is inactive.
    static std::optional<double> startOffset(ViewTimeline&);
    static std::optional<double> endOffset(ViewTimeline&);

    // animation.rangeStart and rangeEnd as CSS text ("normal", "entry 25%"). A script gets a CSS Typed OM object.
    static String rangeStart(WebAnimation&);
    static ExceptionOr<void> setRangeStart(WebAnimation&, String&&);
    static String rangeEnd(WebAnimation&);
    static ExceptionOr<void> setRangeEnd(WebAnimation&, String&&);
};

} // namespace WebCore
