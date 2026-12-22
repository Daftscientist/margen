/*
 * Copyright (C) 2011-2025 Apple Inc. All rights reserved.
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

#include "CSSPrimitiveNumericTypes.h"
#include "CSSValue.h"
#include <wtf/Function.h>
#include <wtf/Vector.h>

namespace WebCore {

// A cross-fade of images, in the two grammars the engine reads.
//
//   cross-fade( <cf-image># )                          CSS Images 4: any number of images, each with an optional percentage
//   -webkit-cross-fade( <image>, <image>, <progress> ) the prefixed form of the first draft: two images and a progress
//
// The style builder paints a cross-fade as two images and a progress, so the value always answers fromValueOrNone(),
// toValueOrNone() and progress(). For the prefixed form these are what the author wrote. For the unprefixed form they are the
// same blend as nested pairs (see the comment on create() below), while entries() keeps what the author wrote, which is what
// the value serializes as.
class CSSCrossfadeValue final : public CSSValue {
public:
    using Progress = CSS::NumberOrPercentageResolvedToNumber<CSS::ClosedUnitRangeClampBoth, CSS::ClosedPercentageRangeClampBoth>;
    using Percentage = CSS::Percentage<CSS::ClosedPercentageRange>;

    // One <cf-image>: an image or a bare <color>, and the percentage written next to it.
    struct Entry {
        // A bare <color> is held as a color image, so every entry paints the same way.
        Ref<CSSValue> image;
        // True when the author wrote a bare <color> (red) and not the image() function (image(red)); only serialization tells the two apart.
        bool isBareColor { false };
        // Evaluated (a raw percentage in [0, 100]); empty when the author wrote none.
        std::optional<Percentage> percentage;

        bool operator==(const Entry&) const;
    };

    // The prefixed form, and the form that style computation hands back: `from` and `to` (either may be `none`) and the share of `to`.
    static Ref<CSSCrossfadeValue> create(Ref<CSSValue>&& fromValueOrNone, Ref<CSSValue>&& toValueOrNone, Progress&&, bool isPrefixed);

    // The unprefixed form. The entries must not be empty. Their weights are worked out as CSS Images 4 says: an image without a
    // percentage takes an equal share of what the percentages leave of 100%, weights adding up to more than 100% are scaled
    // down to 100%, and what is left when they add up to less is transparent. The blend is then written as nested pairs: the
    // first image is crossed with the second at the second's share of the two, that with the third at the third's share of the
    // three, and so on, with `none` as the last image when something is left transparent.
    static Ref<CSSCrossfadeValue> create(Vector<Entry>&&);

    ~CSSCrossfadeValue();

    bool equals(const CSSCrossfadeValue&) const;
    bool equalInputImages(const CSSCrossfadeValue&) const;

    String customCSSText(const CSS::SerializationContext&) const;
    bool isPrefixed() const { return m_isPrefixed; }

    // What the author wrote in the unprefixed grammar; empty for a value made by the other create().
    const Vector<Entry>& entries() const LIFETIME_BOUND { return m_entries; }

    const CSSValue& fromValueOrNone() const LIFETIME_BOUND { return m_fromValueOrNone; }
    const CSSValue& toValueOrNone() const LIFETIME_BOUND { return m_toValueOrNone; }
    const Progress& progress() const LIFETIME_BOUND { return m_progress; }

    IterationStatus customVisitChildren(NOESCAPE const Function<IterationStatus(CSSValue&)>& func) const
    {
        // The blend reaches every image of the entries, nested pairs included.
        if (func(m_fromValueOrNone.get()) == IterationStatus::Done)
            return IterationStatus::Done;
        if (func(m_toValueOrNone.get()) == IterationStatus::Done)
            return IterationStatus::Done;
        return IterationStatus::Continue;
    }

private:
    CSSCrossfadeValue(Ref<CSSValue>&& fromValueOrNone, Ref<CSSValue>&& toValueOrNone, Progress&&, bool isPrefixed, Vector<Entry>&& entries);

    const Ref<CSSValue> m_fromValueOrNone;
    const Ref<CSSValue> m_toValueOrNone;
    const Progress m_progress;
    const Vector<Entry> m_entries;
    bool m_isPrefixed;
};

} // namespace WebCore

SPECIALIZE_TYPE_TRAITS_CSS_VALUE(CSSCrossfadeValue, isCrossfadeValue())
