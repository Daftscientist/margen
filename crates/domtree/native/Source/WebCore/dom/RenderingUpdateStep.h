// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <cstdint>
#include <wtf/OptionSet.h>

namespace WebCore {

enum class RenderingUpdateStep : uint32_t {
Reveal                              = 1 << 0,
Resize                              = 1 << 1,
Scroll                              = 1 << 2,
MediaQueryEvaluation                = 1 << 3,
Animations                          = 1 << 4,
Fullscreen                          = 1 << 5,
AnimationFrameCallbacks             = 1 << 6,
UpdateContentRelevancy              = 1 << 7,
PerformPendingViewTransitions       = 1 << 8,
IntersectionObservations            = 1 << 9,
ResizeObservations                  = 1 << 10,
PaintTiming                         = 1 << 11,
EventTiming                         = 1 << 12,
Images                              = 1 << 13,
WheelEventMonitorCallbacks          = 1 << 14,
CursorUpdate                        = 1 << 15,
EventRegionUpdate                   = 1 << 16,
LayerFlush                          = 1 << 17,
#if ENABLE(ASYNC_SCROLLING)
ScrollingTreeUpdate                 = 1 << 18,
#endif
FlushAutofocusCandidates            = 1 << 19,
VideoFrameCallbacks                 = 1 << 20,
PrepareCanvasesForDisplayOrFlush    = 1 << 21,
CaretAnimation                      = 1 << 22,
FocusFixup                          = 1 << 23,
UpdateValidationMessagePositions    = 1 << 25,
#if ENABLE(ACCESSIBILITY_ISOLATED_TREE)
AccessibilityRegionUpdate           = 1 << 26,
#endif
RestoreScrollPositionAndViewState   = 1 << 27,
AdjustVisibility                    = 1 << 28,
SnapshottedScrollOffsets            = 1 << 29,
#if ENABLE(MODEL_ELEMENT_IMMERSIVE)
Immersive                           = 1 << 30,
#endif

};

} // namespace WebCore
