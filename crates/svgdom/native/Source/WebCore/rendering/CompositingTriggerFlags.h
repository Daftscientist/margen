// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <cstdint>
#include <wtf/OptionSet.h>

namespace WebCore {

enum CompositingTrigger {
    ThreeDTransformTrigger = 1 << 0,
    VideoTrigger = 1 << 1,
    PluginTrigger = 1 << 2,
    CanvasTrigger = 1 << 3,
    AnimationTrigger = 1 << 4,
    FilterTrigger = 1 << 5,
    ScrollableNonMainFrameTrigger = 1 << 6,
    AnimatedOpacityTrigger = 1 << 7,
    AllTriggers = 0xFFFFFFFF
};
typedef unsigned CompositingTriggerFlags;

} // namespace WebCore
