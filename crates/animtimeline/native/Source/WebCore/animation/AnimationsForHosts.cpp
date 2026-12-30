// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "AnimationsForHosts.h"

#include "CSSNumericValue.h"
#include "CSSParserTokenRange.h"
#include "CSSTokenizer.h"
#include "CSSUnitValue.h"
#include "Document.h"
#include "DocumentAnimationExtension.h"
#include "Element.h"
#include "NodeDocument.h"
#include "ViewTimeline.h"
#include "glue/web_animations.h"
#include <wtf/text/MakeString.h>

namespace WebCore {

ExceptionOr<Ref<WebAnimation>> AnimationsForHosts::animate(Element& element, Vector<KeyframeEffect::HostKeyframe>&& keyframes, Variant<double, KeyframeAnimationOptions>&& options)
{
    // https://drafts.csswg.org/web-animations-1/#dom-animatable-animate

    Ref document = element.document();
    std::optional<KeyframeAnimationOptions> members;
    Variant<double, KeyframeEffectOptions> effectOptions;
    if (auto* duration = std::get_if<double>(&options))
        effectOptions = *duration;
    else {
        members = std::get<KeyframeAnimationOptions>(WTF::move(options));
        effectOptions = static_cast<const KeyframeEffectOptions&>(*members);
    }

    auto effect = KeyframeEffect::create(document, &element, WTF::move(keyframes), WTF::move(effectOptions));
    if (effect.hasException())
        return effect.releaseException();

    // The animation's timeline is the document's, which the host moves.
    DocumentAnimationExtension::ensureTimelinesController(document);
    Ref animation = WebAnimation::create(document, effect.releaseReturnValue().ptr());
    if (members) {
        animation->setId(WTF::move(members->id));
        if (members->timeline)
            animation->setTimeline(WTF::move(*members->timeline));
        if (auto result = animation->setBindingsRangeStart(WTF::move(members->rangeStart)); result.hasException())
            return result.releaseException();
        if (auto result = animation->setBindingsRangeEnd(WTF::move(members->rangeEnd)); result.hasException())
            return result.releaseException();
    } else
        animation->setId(String { emptyString() });

    if (auto result = animation->play(); result.hasException())
        return result.releaseException();
    return animation;
}

static ExceptionOr<Ref<Document>> documentOf(AnimationEffect& effect)
{
    if (RefPtr keyframeEffect = dynamicDowncast<KeyframeEffect>(effect)) {
        if (RefPtr document = keyframeEffect->document())
            return document.releaseNonNull();
    }
    return Exception { ExceptionCode::InvalidStateError, "The document of the effect is gone"_s };
}

ExceptionOr<void> AnimationsForHosts::updateTiming(AnimationEffect& effect, OptionalEffectTiming&& timing)
{
    auto document = documentOf(effect);
    if (document.hasException())
        return document.releaseException();
    return effect.bindingsUpdateTiming(document.releaseReturnValue(), timing);
}

ExceptionOr<void> AnimationsForHosts::setKeyframes(KeyframeEffect& effect, Vector<KeyframeEffect::HostKeyframe>&& keyframes)
{
    auto document = documentOf(effect);
    if (document.hasException())
        return document.releaseException();
    return effect.setKeyframesFromHost(document.releaseReturnValue(), WTF::move(keyframes));
}

AnimationsForHosts::Time AnimationsForHosts::toTime(const WebAnimationTime& time)
{
    if (auto percentage = time.percentage())
        return makeString(*percentage, '%');
    return time.time().value_or(0_s).milliseconds();
}

WebAnimationTime AnimationsForHosts::fromTime(Time&& time)
{
    if (auto* milliseconds = std::get_if<double>(&time))
        return CSSNumberish { *milliseconds };

    CSSTokenizer tokenizer(std::get<String>(time));
    auto range = tokenizer.tokenRange();
    range.consumeWhitespace();
    auto token = range.consumeIncludingWhitespace();
    if (!range.atEnd() || (token.type() != NumberToken && token.type() != PercentageToken && token.type() != DimensionToken))
        return { };
    return CSSNumberish { Ref<CSSNumericValue> { CSSUnitValue::create(token.numericValue(), token.unitType()) } };
}

static std::optional<WebAnimationTime> fromOptionalTime(std::optional<AnimationsForHosts::Time>&& time)
{
    if (!time)
        return std::nullopt;
    return AnimationsForHosts::fromTime(WTF::move(*time));
}

std::optional<WebAnimationTime> AnimationsForHosts::startTime(WebAnimation& animation)
{
    return animation.bindingsStartTime();
}

ExceptionOr<void> AnimationsForHosts::setStartTime(WebAnimation& animation, std::optional<Time>&& time)
{
    return animation.setBindingsStartTime(fromOptionalTime(WTF::move(time)));
}

std::optional<WebAnimationTime> AnimationsForHosts::currentTime(WebAnimation& animation)
{
    return animation.bindingsCurrentTime();
}

ExceptionOr<void> AnimationsForHosts::setCurrentTime(WebAnimation& animation, std::optional<Time>&& time)
{
    return animation.setBindingsCurrentTime(fromOptionalTime(WTF::move(time)));
}

static std::optional<double> pixels(ViewTimeline& timeline, Ref<CSSNumericValue>&& offset)
{
    RefPtr value = dynamicDowncast<CSSUnitValue>(offset.get());
    if (!timeline.currentTime() || !value)
        return std::nullopt;
    return value->value();
}

std::optional<double> AnimationsForHosts::startOffset(ViewTimeline& timeline)
{
    return pixels(timeline, timeline.startOffset());
}

std::optional<double> AnimationsForHosts::endOffset(ViewTimeline& timeline)
{
    return pixels(timeline, timeline.endOffset());
}

String AnimationsForHosts::rangeStart(WebAnimation& animation)
{
    auto& range = animation.range();
    return timelineRangeText(range.start, range.startZoom);
}

ExceptionOr<void> AnimationsForHosts::setRangeStart(WebAnimation& animation, String&& range)
{
    return animation.setBindingsRangeStart(WTF::move(range));
}

String AnimationsForHosts::rangeEnd(WebAnimation& animation)
{
    auto& range = animation.range();
    return timelineRangeText(range.end, range.endZoom);
}

ExceptionOr<void> AnimationsForHosts::setRangeEnd(WebAnimation& animation, String&& range)
{
    return animation.setBindingsRangeEnd(WTF::move(range));
}

} // namespace WebCore

namespace margen::glue {

margen_status needsAnimations(WebCore::Document& document, WTF::ASCIILiteral member)
{
    if (WebCore::DocumentAnimationExtension::runsAnimations(document))
        return MARGEN_OK;
    return setLastError(MARGEN_NOT_SUPPORTED_ERR, WTF::makeString(member,
        " needs the Animations engine (the animtimeline crate): add MARGEN_ENGINE_STYLE and MARGEN_ENGINE_ANIMATIONS to the window's engines"_s));
}

} // namespace margen::glue
