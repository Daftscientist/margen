/*
 * Copyright (C) 2024 Apple Inc. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include <WebCore/CSSNumericValue.h>
#include <WebCore/CSSOMKeywordValue.h>
#include <WebCore/ExceptionOr.h>
#include <WebCore/TimelineRangeOffset.h>
#include <wtf/Variant.h>
#include <wtf/text/WTFString.h>

namespace WebCore {

namespace Style {
enum class SingleAnimationRangeType : bool;
struct SingleAnimationRangeStart;
struct SingleAnimationRangeEnd;
struct ZoomFactor;
}

class Document;

using TimelineRangeValue = Variant<TimelineRangeOffset, Ref<CSSNumericValue>, Ref<CSSOMKeywordValue>, String>;

// The CSS value of an edge given to an animation: null when none was given (a null string, a dictionary without members), a TypeError
// when it is not an animation range, or depends on the style of an element.
ExceptionOr<RefPtr<CSSValue>> convertToCSSValue(TimelineRangeValue&&, Document&, Style::SingleAnimationRangeType);

// The web-animations bindings form of a style animation range edge (it was a member of the style value types).
TimelineRangeValue toTimelineRangeValue(const Style::SingleAnimationRangeStart&, Style::ZoomFactor);
TimelineRangeValue toTimelineRangeValue(const Style::SingleAnimationRangeEnd&, Style::ZoomFactor);

// The same edge as CSS text: "normal", "50%", "entry 10px".
String timelineRangeText(const Style::SingleAnimationRangeStart&, Style::ZoomFactor);
String timelineRangeText(const Style::SingleAnimationRangeEnd&, Style::ZoomFactor);

} // namespace WebCore

