// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "AnimationsForHosts.h"

#include "Document.h"
#include "DocumentAnimationExtension.h"
#include "Element.h"
#include "NodeDocument.h"
#include "glue/web_animations.h"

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
        animation->setBindingsRangeStart(WTF::move(members->rangeStart));
        animation->setBindingsRangeEnd(WTF::move(members->rangeEnd));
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

static String textOfRange(const TimelineRangeValue& range)
{
    if (auto* text = std::get_if<String>(&range))
        return *text;
    // toTimelineRangeValue() makes nothing else of an edge of the range.
    auto& edge = std::get<TimelineRangeOffset>(range);
    auto offset = edge.offset ? edge.offset->toString() : emptyString();
    if (edge.rangeName.isEmpty() || offset.isEmpty())
        return makeString(edge.rangeName, offset);
    return makeString(edge.rangeName, ' ', offset);
}

String AnimationsForHosts::rangeStart(const WebAnimation& animation)
{
    return textOfRange(animation.bindingsRangeStart());
}

void AnimationsForHosts::setRangeStart(WebAnimation& animation, String&& range)
{
    animation.setBindingsRangeStart(WTF::move(range));
}

String AnimationsForHosts::rangeEnd(const WebAnimation& animation)
{
    return textOfRange(animation.bindingsRangeEnd());
}

void AnimationsForHosts::setRangeEnd(WebAnimation& animation, String&& range)
{
    animation.setBindingsRangeEnd(WTF::move(range));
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
