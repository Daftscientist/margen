/*
 * Copyright (C) 2026 Samuel Weinig <sam@webkit.org>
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
#include <WebCore/StyleValueTypes.h>
#include <wtf/RefCounted.h>
#include <wtf/RefPtr.h>
#include <wtf/Vector.h>

namespace WebCore {

namespace CSS {
struct CounterStyle;
}

namespace Style {

// symbols() = symbols( <symbols-type>? [ <string> | <image> ]+ )
// <symbols-type> = cyclic | numeric | alphabetic | symbolic | fixed
// https://drafts.csswg.org/css-counter-styles-3/#symbols-function
//
// An anonymous counter style. It is shared by reference between the computed styles that use it.
// <image> symbols are not supported (docs/STUBS.md).
struct SymbolsFunction : RefCounted<SymbolsFunction> {
    enum class Type : uint8_t { Cyclic, Numeric, Alphabetic, Symbolic, Fixed };

    static Ref<SymbolsFunction> create(Type type, Vector<AtomString>&& symbols)
    {
        return adoptRef(*new SymbolsFunction(type, WTF::move(symbols)));
    }

    // True when both are absent or have the same type and symbols.
    static bool areEqual(const RefPtr<const SymbolsFunction>& a, const RefPtr<const SymbolsFunction>& b)
    {
        if (!a || !b)
            return !a && !b;
        return a->type == b->type && a->symbols == b->symbols;
    }

    const Type type;
    const Vector<AtomString> symbols;

private:
    SymbolsFunction(Type type, Vector<AtomString>&& symbols)
        : type { type }
        , symbols { WTF::move(symbols) }
    {
    }
};

// <counter-style> = <counter-style-name excluding=none> | <symbols()>
// https://drafts.csswg.org/css-counter-styles-3/#typedef-counter-style
struct CounterStyle {
    // The name of the counter style; empty when the counter style is a symbols() function.
    CustomIdent identifier;
    // The anonymous counter style of a symbols() function; null when the counter style has a name.
    RefPtr<const SymbolsFunction> symbols { };

    bool operator==(const CounterStyle& other) const { return identifier == other.identifier && SymbolsFunction::areEqual(symbols, other.symbols); }
    bool operator==(const CustomIdent& other) const { return identifier == other; }
    bool operator==(const AtomString& other) const { return identifier.value == other; }
    bool operator==(CSSValueID other) const { return identifier.value == nameString(other); }
};
DEFINE_TYPE_WRAPPER_GET(CounterStyle, identifier);

// MARK: - Conversion

template<> struct ToCSS<CounterStyle> { auto operator()(const CounterStyle&, const Style::ComputedStyle&) -> CSS::CounterStyle; };
template<> struct ToStyle<CSS::CounterStyle> { auto operator()(const CSS::CounterStyle&, const BuilderState&) -> CounterStyle; };
template<> struct CSSValueConversion<CounterStyle> { auto operator()(BuilderState&, const CSSValue&) -> CounterStyle; };
template<> struct Serialize<CounterStyle> { void operator()(StringBuilder&, const CSS::SerializationContext&, const Style::ComputedStyle&, const CounterStyle&); };

// Conversions between the symbols() function of a <counter-style> and the CSSValue that list-style-type stores.
Ref<const SymbolsFunction> toStyleSymbolsFunction(BuilderState&, const CSSValue&);
Ref<CSSValue> createCSSValueForSymbolsFunction(const SymbolsFunction&);

} // namespace Style
} // namespace WebCore

DEFINE_TUPLE_LIKE_CONFORMANCE_FOR_TYPE_WRAPPER(WebCore::Style::CounterStyle)
