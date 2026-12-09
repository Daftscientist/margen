/*
 * Copyright (C) 2024 Samuel Weinig <sam@webkit.org>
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
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include "StyleStepsEasingFunction.h"
#include "TimingFunction.h"

namespace WebCore {
namespace Style {

inline StepsTimingFunction::StepPosition NODELETE toStepPosition(CSS::Keyword::JumpStart)
{
    return StepsTimingFunction::StepPosition::JumpStart;
}

inline StepsTimingFunction::StepPosition NODELETE toStepPosition(CSS::Keyword::JumpEnd)
{
    return StepsTimingFunction::StepPosition::JumpEnd;
}

inline StepsTimingFunction::StepPosition NODELETE toStepPosition(CSS::Keyword::JumpBoth)
{
    return StepsTimingFunction::StepPosition::JumpBoth;
}

inline StepsTimingFunction::StepPosition NODELETE toStepPosition(CSS::Keyword::Start)
{
    return StepsTimingFunction::StepPosition::Start;
}

inline StepsTimingFunction::StepPosition NODELETE toStepPosition(CSS::Keyword::End)
{
    return StepsTimingFunction::StepPosition::End;
}

inline StepsTimingFunction::StepPosition NODELETE toStepPosition(CSS::Keyword::JumpNone)
{
    return StepsTimingFunction::StepPosition::JumpNone;
}

} // namespace Style
} // namespace WebCore
