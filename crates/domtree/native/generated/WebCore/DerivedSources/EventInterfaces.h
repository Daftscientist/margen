/*
 * THIS FILE WAS AUTOMATICALLY GENERATED, DO NOT EDIT.
 *
 * Copyright (C) 2011 Google Inc. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY GOOGLE, INC. ``AS IS'' AND ANY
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

namespace WebCore {

enum class EventInterfaceType : uint8_t {
    Invalid = 0,
#if ENABLE(DEVICE_ORIENTATION)
    DeviceMotionEvent = 1,
    DeviceOrientationEvent = 2,
#endif
#if ENABLE(IOS_GESTURE_EVENTS) || ENABLE(MAC_GESTURE_EVENTS)
    GestureEvent = 3,
#endif
#if ENABLE(ORIENTATION_EVENTS)
#endif
#if ENABLE(TOUCH_EVENTS)
    TouchEvent = 4,
#endif
    AnimationPlaybackEvent = 5,
    BeforeUnloadEvent = 6,
    CSSAnimationEvent = 7,
    CSSTransitionEvent = 8,
    ClipboardEvent = 9,
    CommandEvent = 10,
    CompositionEvent = 11,
    ContentVisibilityAutoStateChangeEvent = 12,
    CustomEvent = 13,
    DragEvent = 14,
    Event = 15,
    FocusEvent = 16,
    FormDataEvent = 17,
    HashChangeEvent = 18,
    InputEvent = 19,
    KeyboardEvent = 20,
    MediaQueryListEvent = 21,
    MouseEvent = 22,
    MutationEvent = 23,
    NavigateEvent = 24,
    NavigationCurrentEntryChangeEvent = 25,
    PageRevealEvent = 26,
    PageSwapEvent = 27,
    PageTransitionEvent = 28,
    PointerEvent = 29,
    PopStateEvent = 30,
    ProgressEvent = 31,
    PromiseRejectionEvent = 32,
    SecurityPolicyViolationEvent = 33,
    SubmitEvent = 34,
    TextEvent = 35,
    ToggleEvent = 36,
    UIEvent = 37,
    WheelEvent = 38,
};

} // namespace WebCore
