// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/LayoutRect.h>
#include <WebCore/ScrollAlignment.h>
#include <WebCore/ScrollBehavior.h>
#include <WebCore/ScrollTypes.h>

namespace WebCore {
enum class AllowScrollingOverflowHidden : bool { No, Yes };
enum class ShouldAllowCrossOriginScrolling : bool { No, Yes };
enum class SkipScrollingTargetElement : bool { No, Yes };

struct ScrollRectToVisibleOptions {
    SelectionRevealMode revealMode { SelectionRevealMode::Reveal };
    ScrollAlignment alignX { ScrollAlignment::alignCenterIfNeeded };
    ScrollAlignment alignY { ScrollAlignment::alignCenterIfNeeded };
    ShouldAllowCrossOriginScrolling shouldAllowCrossOriginScrolling { ShouldAllowCrossOriginScrolling::No };
    ScrollBehavior behavior { ScrollBehavior::Auto };
    OnlyAllowForwardScrolling onlyAllowForwardScrolling { OnlyAllowForwardScrolling::No };
    AllowScrollingOverflowHidden allowScrollingOverflowHidden { AllowScrollingOverflowHidden::Yes };
    std::optional<LayoutRect> visibilityCheckRect { std::nullopt };
    SkipScrollingTargetElement skipScrollingTargetElement { SkipScrollingTargetElement::No };
};
}
