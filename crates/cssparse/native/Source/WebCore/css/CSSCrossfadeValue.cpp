/*
 * Copyright (C) 2011-2021 Apple Inc. All rights reserved.
 * Copyright (C) 2013 Adobe Systems Incorporated. All rights reserved.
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

#include "config.h"
#include "CSSCrossfadeValue.h"

#include "CSSColorImageValue.h"
#include "CSSKeywordValue.h"
#include "CSSPrimitiveNumericTypes+Serialization.h"
#include "CSSValuePool.h"
#include <wtf/text/MakeString.h>
#include <wtf/text/StringBuilder.h>

namespace WebCore {

// Weights closer to nothing than this are nothing: it absorbs the error of adding up percentages such as 33 + 33 + 34.
static constexpr double weightTolerance = 1e-9;

inline CSSCrossfadeValue::CSSCrossfadeValue(Ref<CSSValue>&& fromValueOrNone, Ref<CSSValue>&& toValueOrNone, Progress&& progress, bool isPrefixed, Vector<Entry>&& entries)
    : CSSValue { ClassType::Crossfade }
    , m_fromValueOrNone { WTF::move(fromValueOrNone) }
    , m_toValueOrNone { WTF::move(toValueOrNone) }
    , m_progress { WTF::move(progress) }
    , m_entries { WTF::move(entries) }
    , m_isPrefixed { isPrefixed }
{
}

bool CSSCrossfadeValue::Entry::operator==(const Entry& other) const
{
    return compareCSSValue(image, other.image)
        && isBareColor == other.isBareColor
        && percentage == other.percentage;
}

Ref<CSSCrossfadeValue> CSSCrossfadeValue::create(Ref<CSSValue>&& fromValueOrNone, Ref<CSSValue>&& toValueOrNone, Progress&& progress, bool isPrefixed)
{
    return adoptRef(*new CSSCrossfadeValue(WTF::move(fromValueOrNone), WTF::move(toValueOrNone), WTF::move(progress), isPrefixed, { }));
}

// The share of the whole (0 to 1) of each entry, in order.
static Vector<double> resolveWeights(const Vector<CSSCrossfadeValue::Entry>& entries)
{
    auto fraction = [](const CSSCrossfadeValue::Percentage& percentage) {
        auto raw = percentage.raw();
        return raw ? raw->value / 100.0 : 0.0;
    };

    double specifiedSum = 0;
    unsigned unspecifiedCount = 0;
    for (auto& entry : entries) {
        if (entry.percentage)
            specifiedSum += fraction(*entry.percentage);
        else
            ++unspecifiedCount;
    }

    // Entries without a percentage share what the others leave; nothing is left when they already add up to 100% or more.
    double unspecifiedShare = unspecifiedCount ? std::max(0.0, 1.0 - specifiedSum) / unspecifiedCount : 0.0;

    Vector<double> weights;
    weights.reserveInitialCapacity(entries.size());
    double total = 0;
    for (auto& entry : entries) {
        double weight = entry.percentage ? fraction(*entry.percentage) : unspecifiedShare;
        weights.append(weight);
        total += weight;
    }

    // More than 100% is scaled down to 100%.
    if (total > 1.0) {
        for (auto& weight : weights)
            weight /= total;
    }
    return weights;
}

static CSSCrossfadeValue::Progress progressOf(double fraction)
{
    return CSSCrossfadeValue::Progress { CSSCrossfadeValue::Progress::Number::Raw { fraction } };
}

Ref<CSSCrossfadeValue> CSSCrossfadeValue::create(Vector<Entry>&& entries)
{
    ASSERT(!entries.isEmpty());

    auto weights = resolveWeights(entries);

    double total = 0;
    for (double weight : weights)
        total += weight;
    double transparentShare = 1.0 - total;
    if (transparentShare < weightTolerance)
        transparentShare = 0;

    // Each step crosses what has been built so far with one more image, at that image's share of everything built so far.
    struct Step {
        Ref<CSSValue> image;
        double progress;
    };
    Vector<Step> steps;
    double sumSoFar = weights[0];
    for (size_t i = 1; i < entries.size(); ++i) {
        double sum = sumSoFar + weights[i];
        steps.append({ entries[i].image.copyRef(), sum > 0 ? weights[i] / sum : 0.0 });
        sumSoFar = sum;
    }
    // What the weights leave of 100% is `none`; its share of the whole is that remainder, as the images before it add up to the rest.
    if (transparentShare > 0)
        steps.append({ CSSKeywordValue::create(CSSValueNone), transparentShare });
    // One image at 100% is that image crossed with nothing at no progress.
    if (steps.isEmpty())
        steps.append({ CSSKeywordValue::create(CSSValueNone), 0.0 });

    // The last step is this value's own pair; the earlier ones are nested inside its first image.
    Ref<CSSValue> from = entries[0].image.copyRef();
    for (size_t i = 0; i + 1 < steps.size(); ++i)
        from = create(WTF::move(from), steps[i].image.copyRef(), progressOf(steps[i].progress), false);

    auto& last = steps.last();
    return adoptRef(*new CSSCrossfadeValue(WTF::move(from), last.image.copyRef(), progressOf(last.progress), false, WTF::move(entries)));
}

CSSCrossfadeValue::~CSSCrossfadeValue() = default;

bool CSSCrossfadeValue::equals(const CSSCrossfadeValue& other) const
{
    if (!m_entries.isEmpty() || !other.m_entries.isEmpty())
        return m_entries == other.m_entries;

    return equalInputImages(other)
        && m_progress == other.m_progress;
}

bool CSSCrossfadeValue::equalInputImages(const CSSCrossfadeValue& other) const
{
    return compareCSSValue(m_fromValueOrNone, other.m_fromValueOrNone)
        && compareCSSValue(m_toValueOrNone, other.m_toValueOrNone);
}

// The share of `to` as a number from 0 to 1, when it is known without evaluating a calc().
static std::optional<double> progressFraction(const CSSCrossfadeValue::Progress& progress)
{
    return progress.switchOn(
        [](const CSSCrossfadeValue::Progress::Number& number) -> std::optional<double> {
            if (auto raw = number.raw())
                return raw->value;
            return std::nullopt;
        },
        [](const CSSCrossfadeValue::Progress::Percentage& percentage) -> std::optional<double> {
            if (auto raw = percentage.raw())
                return raw->value / 100.0;
            return std::nullopt;
        }
    );
}

static String serializeEntries(const Vector<CSSCrossfadeValue::Entry>& entries, const CSS::SerializationContext& context)
{
    StringBuilder builder;
    builder.append("cross-fade("_s);
    bool first = true;
    for (auto& entry : entries) {
        if (!std::exchange(first, false))
            builder.append(", "_s);
        if (entry.isBareColor)
            builder.append(CSS::serializationForCSS(context, downcast<CSSColorImageValue>(entry.image.get()).color()));
        else
            builder.append(entry.image->cssText(context));
        if (entry.percentage) {
            builder.append(' ');
            builder.append(CSS::serializationForCSS(context, *entry.percentage));
        }
    }
    builder.append(')');
    return builder.toString();
}

// A pair made by style computation, in the unprefixed grammar: `from` at the rest of the progress and `to` at the progress,
// leaving out the one that is `none`. Empty when that cannot be written (both are `none`, or the progress is a calc()).
static std::optional<String> serializePairAsEntries(const CSSValue& from, const CSSValue& to, const CSSCrossfadeValue::Progress& progress, const CSS::SerializationContext& context)
{
    auto fraction = progressFraction(progress);
    if (!fraction)
        return std::nullopt;

    auto isNone = [](const CSSValue& value) {
        auto* keyword = dynamicDowncast<CSSKeywordValue>(value);
        return keyword && keyword->valueID() == CSSValueNone;
    };

    auto percentageText = [&](double share) {
        return CSS::serializationForCSS(context, CSSCrossfadeValue::Percentage { CSS::PercentageRaw<CSS::ClosedPercentageRange> { share * 100.0 } });
    };

    bool fromIsNone = isNone(from);
    bool toIsNone = isNone(to);
    if (fromIsNone && toIsNone)
        return std::nullopt;

    // A color image is written as the color, the shorter form of the same value.
    auto imageText = [&](const CSSValue& value) {
        if (auto* colorImage = dynamicDowncast<CSSColorImageValue>(value))
            return CSS::serializationForCSS(context, colorImage->color());
        return value.cssText(context);
    };

    if (toIsNone)
        return makeString("cross-fade("_s, imageText(from), ' ', percentageText(1.0 - *fraction), ')');
    if (fromIsNone)
        return makeString("cross-fade("_s, imageText(to), ' ', percentageText(*fraction), ')');
    return makeString("cross-fade("_s, imageText(from), ' ', percentageText(1.0 - *fraction), ", "_s, imageText(to), ' ', percentageText(*fraction), ')');
}

String CSSCrossfadeValue::customCSSText(const CSS::SerializationContext& context) const
{
    if (!m_entries.isEmpty())
        return serializeEntries(m_entries, context);

    // Only the prefixed grammar has a place for a progress. The pair that style computation derives from an unprefixed
    // cross-fade() is written in its own grammar, so that the computed value can be read back.
    if (!m_isPrefixed) {
        if (auto text = serializePairAsEntries(m_fromValueOrNone, m_toValueOrNone, m_progress, context))
            return *text;
    }

    return makeString(m_isPrefixed ? "-webkit-"_s : ""_s, "cross-fade("_s, m_fromValueOrNone->cssText(context), ", "_s, m_toValueOrNone->cssText(context), ", "_s, CSS::serializationForCSS(context, m_progress), ')');
}

} // namespace WebCore
