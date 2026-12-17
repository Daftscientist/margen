/*
 * Copyright (C) 2026 Margen contributors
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
 * THIS SOFTWARE IS PROVIDED BY THE AUTHORS ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE AUTHORS OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include "CSSValueKeywords.h"
#include "FontCascadeDescription.h"

namespace WebCore {

// A font description keeps its CSS keyword size (`xx-small` to `xxx-large`) as a number from 1 to 8, or 0 when the
// size came from no keyword (FontCascadeDescription::keywordSize()). These two convert between that number and the
// CSS keyword. They were members of FontCascadeDescription; they live here so that the font layer needs no CSS
// keyword table.

inline CSSValueID keywordSizeAsIdentifier(const FontCascadeDescription& description)
{
    auto keywordSize = description.keywordSize();
    CSSValueID identifier = keywordSize ? static_cast<CSSValueID>(CSSValueXxSmall + keywordSize - 1) : CSSValueInvalid;
    ASSERT(identifier == CSSValueInvalid || (identifier >= CSSValueXxSmall && identifier <= CSSValueXxxLarge));
    return identifier;
}

inline void setKeywordSizeFromIdentifier(FontCascadeDescription& description, CSSValueID identifier)
{
    ASSERT(!identifier || (identifier >= CSSValueXxSmall && identifier <= CSSValueXxxLarge));
    static_assert(CSSValueXxxLarge - CSSValueXxSmall + 1 == 8, "Maximum keyword size should be 8.");
    description.setKeywordSize(identifier ? identifier - CSSValueXxSmall + 1 : 0);
}

} // namespace WebCore
