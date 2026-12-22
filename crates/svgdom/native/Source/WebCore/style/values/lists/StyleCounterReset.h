/*
 * Copyright (C) 2025 Samuel Weinig <sam@webkit.org>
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

#include <WebCore/StyleCustomIdent.h>
#include <WebCore/StylePrimitiveNumericTypes.h>

namespace WebCore {
namespace Style {

// <'counter-reset'> = [ <counter-name> <integer>?@(default=0) | <reversed-counter-name> <integer>? ]+ | none
// https://drafts.csswg.org/css-lists/#propdef-counter-reset

// <counter-reset-value> = [ <counter-name> <integer>?@(default=0) | <reversed-counter-name> <integer>? ]
//
// <reversed-counter-name> = reversed( <counter-name> )
// A reversed counter without an integer has no starting value here: it gets one when the counter is used, from
// the elements that increment it (https://drafts.csswg.org/css-lists/#instantiate-a-counter). A counter that is
// not reversed always has its integer.
struct CounterResetValue {
    CustomIdent name;
    bool isReversed { false };
    std::optional<Integer<>> value;

    bool operator==(const CounterResetValue&) const = default;
};

// <counter-reset-list> = <counter-reset-value>+
using CounterResetList = SpaceSeparatedFixedVector<CounterResetValue>;

// <'counter-reset'> = <counter-reset-list> | none
struct CounterReset : ListOrNone<CounterResetList> {
    using ListOrNone<CounterResetList>::ListOrNone;
};

// MARK: - Conversion

template<> struct CSSValueConversion<CounterResetValue> { auto operator()(BuilderState&, const CSSValue&) -> CounterResetValue; };
template<> struct CSSValueCreation<CounterResetValue> { auto operator()(CSSValuePool&, const Style::ComputedStyle&, const CounterResetValue&) -> Ref<CSSValue>; };
template<> struct Serialize<CounterResetValue> { void operator()(StringBuilder&, const CSS::SerializationContext&, const Style::ComputedStyle&, const CounterResetValue&); };

} // namespace Style
} // namespace WebCore

DEFINE_VARIANT_LIKE_CONFORMANCE(WebCore::Style::CounterReset)
