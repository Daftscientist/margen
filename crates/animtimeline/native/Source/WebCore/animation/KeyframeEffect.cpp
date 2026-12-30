/*
 * Copyright (C) 2017-2026 Apple Inc. All rights reserved.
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
#include "KeyframeEffect.h"

#include "AnimationRenderServices.h"
#include "AnimationTimelinesController.h"
#include "CSSAnimation.h"
#include "CSSKeyframeRule.h"
#include "CSSNumericFactory.h"
#include "CSSParserContext.h"
#include "CSSParserTokenRange.h"
#include "CSSPropertyNames.h"
#include "CompositeOperationParsing.h"
#include "ComputedStyleSerializer.h"
#include "CSSPropertyParser.h"
#include "CSSPropertyParserConsumer+Animations.h"
#include "CSSPropertyParserConsumer+Easing.h"
#include "CSSPropertyParserConsumer+MetaConsumer.h"
#include "CSSPropertyParserConsumer+NumberDefinitions.h"
#include "CSSPropertyParserState.h"
#include "CSSSelector.h"
#include "CSSSerializationContext.h"
#include "CSSStyleProperties.h"
#include "CSSTransition.h"
#include "CSSTokenizer.h"
#include "CSSUnitValue.h"
#include "CSSValue.h"
#include "CSSValueKeywords.h"
#include "CSSValuePool.h"
#include "DocumentAnimationExtension.h"
#include "DocumentQuirks.h"
#include "Element.h"
#include "ElementRareData.h"
#include "EventLoop.h"
#include "FontCascade.h"
#include "GeometryUtilities.h"
#include "KeyframeEffectStack.h"
#include "Logging.h"
#include "NodeDocument.h"
#include "MutableStyleProperties.h"
#include "PostResolutionCallbackScope.h"
#include "PropertyAllowlist.h"
#include "RendererFreeDocumentUpdateDriver.h"
#include "ScriptDisallowedScope.h"
#include "ScrollTimeline.h"
#include "Settings.h"
#include "StyleAdjuster.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleDocumentScope.h"
#include "StyleEasingFunction.h"
#include "StyleInterpolation.h"
#include "StylePendingResources.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include "StylePrimitiveNumericTypes+DeprecatedConversions.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StyleProperties.h"
#include "StylePropertyShorthand.h"
#include "StyleResolver.h"
#include "StyleScope.h"
#include "StyleSingleAnimationRange.h"
#include "StyleTransformResolver.h"
#include "StyleWillChange.h"
#include "StyledElement.h"
#include "TimelineRangeOffset.h"
#include "TimingFunction.h"
#include "TransformOperationData.h"
#include "TransformOperationsSharedPrimitivesPrefix.h"
#include "TranslateTransformOperation.h"
#include "ViewTimeline.h"
#include <ranges>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/UUID.h>
#include <wtf/text/MakeString.h>
#include <wtf/text/StringBuilder.h>
#include <wtf/text/TextStream.h>

#if ENABLE(THREADED_ANIMATIONS)
#include "AcceleratedEffect.h"
#endif


namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(KeyframeEffect);

KeyframeEffect::~KeyframeEffect()
{
    if (m_inTargetEffectStack) {
        if (auto target = targetStyleable()) {
            if (auto* keyframeEffectStack = target->keyframeEffectStack())
                keyframeEffectStack->removeEffect(*this);
        }
    }

    ASSERT(!m_inTargetEffectStack);
}

KeyframeEffect::ParsedKeyframe::ParsedKeyframe()
    : style(MutableStyleProperties::create())
{
}

KeyframeEffect::ParsedKeyframe::~ParsedKeyframe() = default;

static inline void invalidateElement(const std::optional<const Styleable>& styleable)
{
    if (!styleable)
        return;

    Ref element = styleable->element;
    if (element->document().inStyleRecalc())
        return;
    element->invalidateStyleForAnimation();
    // Without the style composer no style update follows the invalidation: the computed styles of the element and its
    // descendants are discarded instead, so that the next read resolves them with the new animated values. Not while
    // such a style is being animated: the effect is then applied to the style being resolved.
    if (!isRendererFree(element->document()) || DocumentAnimationLayer::isAnimatingRendererFreeStyle())
        return;
    DocumentAnimationExtension::animatedStyleDidChange(element->document());
    // Nor while the style of another element is being resolved, which needs those of its ancestors: the rules of a shadow tree
    // are read when the first style in it needs them, and their @keyframes can change an animation that runs. A new version
    // of the document has the next read discard its styles.
    if (postResolutionCallbacksAreSuspended(element->document())) {
        element->document().incDOMTreeVersion();
        return;
    }
    // A layout kept for the document was made from those styles. Its owner looks at how often the styles of the whole
    // document were discarded, so that is what has to happen; the next layout needs all of them anyway. Once is enough for
    // all the effects of a frame: while the root has no style, no layout was made since the last time.
    Ref document = element->document();
    RefPtr root = document->documentElement();
    if (root && root->existingComputedStyle() && DocumentAnimationExtension::keepsLayout(document))
        Style::documentScope(document.get()).discardRendererFreeComputedStyles();
    else
        element->resetComputedStyle();
}

String KeyframeEffect::CSSPropertyIDToIDLAttributeName(CSSPropertyID property)
{
    // https://drafts.csswg.org/web-animations-1/#animation-property-name-to-idl-attribute-name
    // 1. If property follows the <custom-property-name> production, return property.

    // 2. If property refers to the CSS float property, return the string "cssFloat".
    if (property == CSSPropertyFloat)
        return "cssFloat"_s;

    // 3. If property refers to the CSS offset property, return the string "cssOffset".
    if (property == CSSPropertyOffset)
        return "cssOffset"_s;

    // 4. Otherwise, return the result of applying the CSS property to IDL attribute algorithm [CSSOM] to property.
    return nameForIDL(property);
}

static double computedOffset(Style::SingleAnimationRangeName rangeName, Style::Percentage<> offset, const ScrollTimeline* scrollTimeline, WebAnimation* animation)
{
    ScriptDisallowedScope::InMainThread scriptDisallowedScope;

    if ((rangeName == Style::SingleAnimationRangeName::Normal || rangeName == Style::SingleAnimationRangeName::Omitted))
        return Style::evaluate<double>(offset);

    if (!scrollTimeline)
        return std::numeric_limits<double>::quiet_NaN();

    RefPtr viewTimeline = dynamicDowncast<ViewTimeline>(scrollTimeline);
    if (!viewTimeline)
        return Style::evaluate<double>(offset);

    auto [namedRangeStartOffset, namedRangeEndOffset] = viewTimeline->offsetIntervalForTimelineRangeName(rangeName);
    auto namedRangeOffsetDelta = namedRangeEndOffset - namedRangeStartOffset;
    auto computedOffsetWithinNamedRange = namedRangeStartOffset + Style::evaluate<double>(offset) * namedRangeOffsetDelta;

    if (!animation)
        return computedOffsetWithinNamedRange;

    auto attachmentRange = protect(animation)->range();
    if (attachmentRange.isDefault())
        return computedOffsetWithinNamedRange;

    auto [attachmentRangeStartOffset, attachmentRangeEndOffset] = viewTimeline->offsetIntervalForAttachmentRange(attachmentRange);
    auto attachmentRangeOffsetDelta = attachmentRangeEndOffset - attachmentRangeStartOffset;
    return (computedOffsetWithinNamedRange - attachmentRangeStartOffset) / attachmentRangeOffsetDelta;
}

static inline void computeMissingKeyframeOffsets(Vector<KeyframeEffect::ParsedKeyframe>& keyframes, const ScrollTimeline* scrollTimeline, WebAnimation* animation)
{
    // https://drafts.csswg.org/web-animations-1/#compute-missing-keyframe-offsets

    if (keyframes.isEmpty())
        return;

    Vector<KeyframeEffect::ParsedKeyframe*> keyframesWithDoubleOrNullOffset;

    // 1. For each keyframe, in keyframes, let the computed keyframe offset of the keyframe be equal to its keyframe offset value.
    // In our implementation, we only set non-null values to avoid making computedOffset std::optional<double>. Instead, we'll know
    // that a keyframe hasn't had a computed offset by checking if it has a null offset and a 0 computedOffset, since the first
    // keyframe will already have a 0 computedOffset.
    for (auto& keyframe : keyframes) {
        auto& offset = keyframe.offset;
        if (auto* timelineRangeOffset = std::get_if<TimelineRangeOffset>(&offset)) {
            auto rangeName = Style::convertRangeStringToSingleTimelineRangeName(timelineRangeOffset->rangeName);
            RefPtr offsetUnitValue = dynamicDowncast<CSSUnitValue>(timelineRangeOffset->offset);
            ASSERT(offsetUnitValue && offsetUnitValue->unitEnum() == CSSUnitType::CSS_PERCENTAGE);
            keyframe.computedOffset = computedOffset(rangeName, Style::Percentage<> { offsetUnitValue->value() }, scrollTimeline, animation);
        } else {
            keyframesWithDoubleOrNullOffset.append(&keyframe);
            if (auto* doubleValue = std::get_if<double>(&offset))
                keyframe.computedOffset = *doubleValue;
            else
                keyframe.computedOffset = std::numeric_limits<double>::quiet_NaN();
        }
    }

    if (keyframesWithDoubleOrNullOffset.isEmpty())
        return;

    // 2. If keyframes contains more than one keyframe and the computed keyframe offset of the first keyframe in keyframes is null,
    //    set the computed keyframe offset of the first keyframe to 0.
    if (keyframesWithDoubleOrNullOffset.size() > 1 && std::isnan(keyframesWithDoubleOrNullOffset[0]->computedOffset))
        keyframesWithDoubleOrNullOffset[0]->computedOffset = 0;

    // 3. If the computed keyframe offset of the last keyframe in keyframes is null, set its computed keyframe offset to 1.
    if (std::isnan(keyframesWithDoubleOrNullOffset.last()->computedOffset))
        keyframesWithDoubleOrNullOffset.last()->computedOffset = 1;

    // 4. For each pair of keyframes A and B where:
    //    - A appears before B in keyframes, and
    //    - A and B have a computed keyframe offset that is not null, and
    //    - all keyframes between A and B have a null computed keyframe offset,
    //    calculate the computed keyframe offset of each keyframe between A and B as follows:
    //    1. Let offsetk be the computed keyframe offset of a keyframe k.
    //    2. Let n be the number of keyframes between and including A and B minus 1.
    //    3. Let index refer to the position of keyframe in the sequence of keyframes between A and B such that the first keyframe after A has an index of 1.
    //    4. Set the computed keyframe offset of keyframe to offsetA + (offsetB − offsetA) × index / n.

    size_t indexOfLastKeyframeWithNonNullOffset = 0;
    for (size_t i = 1; i < keyframesWithDoubleOrNullOffset.size(); ++i) {
        auto& keyframe = *keyframesWithDoubleOrNullOffset[i];
        // Keyframes with a null offset that don't yet have a non-zero computed offset are keyframes
        // with an offset that needs to be computed.
        if (std::isnan(keyframe.computedOffset))
            continue;
        if (indexOfLastKeyframeWithNonNullOffset != i - 1) {
            double lastNonNullOffset = keyframesWithDoubleOrNullOffset[indexOfLastKeyframeWithNonNullOffset]->computedOffset;
            double offsetDelta = keyframe.computedOffset - lastNonNullOffset;
            double offsetIncrement = offsetDelta / (i - indexOfLastKeyframeWithNonNullOffset);
            size_t indexOfFirstKeyframeWithNullOffset = indexOfLastKeyframeWithNonNullOffset + 1;
            for (size_t j = indexOfFirstKeyframeWithNullOffset; j < i; ++j)
                keyframesWithDoubleOrNullOffset[j]->computedOffset = lastNonNullOffset + (j - indexOfLastKeyframeWithNonNullOffset) * offsetIncrement;
        }
        indexOfLastKeyframeWithNonNullOffset = i;
    }
}

Ref<KeyframeEffect> KeyframeEffect::create(Ref<KeyframeEffect>&& source)
{
    auto keyframeEffect = adoptRef(*new KeyframeEffect(nullptr, { }));
    keyframeEffect->copyPropertiesFromSource(WTF::move(source));
    return keyframeEffect;
}

Ref<KeyframeEffect> KeyframeEffect::create(const Element& target, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
{
    return adoptRef(*new KeyframeEffect(const_cast<Element*>(&target), pseudoElementIdentifier));
}

// The timing members of the options, as the update that sets them all. None when the duration is a CSS Typed OM value that
// is not a time.
static std::optional<OptionalEffectTiming> timingFromOptions(const KeyframeEffectOptions& options)
{
    auto duration = options.durationAsDoubleOrString();
    if (!duration)
        return std::nullopt;
    OptionalEffectTiming timing;
    timing.delay = options.delay;
    timing.endDelay = options.endDelay;
    timing.fill = options.fill;
    timing.iterationStart = options.iterationStart;
    timing.iterations = options.iterations;
    timing.duration = WTF::move(*duration);
    timing.direction = options.direction;
    timing.easing = options.easing;
    return timing;
}

ExceptionOr<Ref<KeyframeEffect>> KeyframeEffect::create(Document& document, Element* target, Vector<HostKeyframe>&& keyframes, Variant<double, KeyframeEffectOptions>&& options)
{
    // https://drafts.csswg.org/web-animations-1/#dom-keyframeeffect-keyframeeffect

    Ref effect = adoptRef(*new KeyframeEffect(target, { }));
    // An effect without a target has no document to parse with; it uses the one it was made in.
    if (!target)
        effect->m_document = document;

    if (auto* duration = std::get_if<double>(&options)) {
        OptionalEffectTiming timing;
        timing.duration = Variant<double, String> { *duration };
        if (auto result = effect->updateTiming(document, timing); result.hasException())
            return result.releaseException();
    } else {
        auto& members = std::get<KeyframeEffectOptions>(options);
        if (auto result = effect->setPseudoElement(members.pseudoElement); result.hasException())
            return result.releaseException();
        auto timing = timingFromOptions(members);
        if (!timing)
            return Exception { ExceptionCode::TypeError, "The duration is not a time"_s };
        if (auto result = effect->updateTiming(document, *timing); result.hasException())
            return result.releaseException();
        effect->setComposite(members.composite);
        effect->setIterationComposite(members.iterationComposite);
    }

    if (auto result = effect->setKeyframesFromHost(document, WTF::move(keyframes)); result.hasException())
        return result.releaseException();
    return effect;
}

KeyframeEffect::KeyframeEffect(Element* target, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
    : m_target(target)
    , m_pseudoElementIdentifier(pseudoElementIdentifier)
{
    ASSERT(!pseudoElementIdentifier || pseudoElementIdentifier->type != PseudoElementType::UserAgentPartFallback);
    if (m_target)
        m_document = m_target->document();
}

void KeyframeEffect::copyPropertiesFromSource(Ref<KeyframeEffect>&& source)
{
    m_target = source->m_target;
    m_pseudoElementIdentifier = source->m_pseudoElementIdentifier;
    m_document = source->m_document;
    m_compositeOperation = source->m_compositeOperation;
    m_iterationCompositeOperation = source->m_iterationCompositeOperation;

    Vector<ParsedKeyframe> parsedKeyframes;
    for (auto& sourceParsedKeyframe : source->m_parsedKeyframes) {
        ParsedKeyframe parsedKeyframe;
        parsedKeyframe.easing = sourceParsedKeyframe.easing;
        parsedKeyframe.offset = sourceParsedKeyframe.offset;
        parsedKeyframe.composite = sourceParsedKeyframe.composite;
        parsedKeyframe.styleStrings = sourceParsedKeyframe.styleStrings;
        parsedKeyframe.customStyleStrings = sourceParsedKeyframe.customStyleStrings;
        parsedKeyframe.computedOffset = sourceParsedKeyframe.computedOffset;
        parsedKeyframe.timingFunction = sourceParsedKeyframe.timingFunction;
        parsedKeyframe.style = protect(sourceParsedKeyframe.style)->mutableCopy();
        parsedKeyframes.append(WTF::move(parsedKeyframe));
    }
    m_parsedKeyframes = WTF::move(parsedKeyframes);

    setFill(source->fill());
    setDelay(source->specifiedDelay());
    setEndDelay(source->specifiedEndDelay());
    setDirection(source->direction());
    setIterations(source->iterations());
    setTimingFunction(source->timingFunction());
    setIterationStart(source->iterationStart());
    setIterationDuration(source->specifiedIterationDuration());

    // Keyframes that were given are resolved again for this effect: a value such as revert-layer has to follow the target's style
    // here too. The effect of a CSS animation or transition has only the resolved ones.
    if (!m_parsedKeyframes.isEmpty()) {
        clearBlendingKeyframes();
        return;
    }

    BlendingKeyframes blendingKeyframes(m_blendingKeyframes.identifier());
    blendingKeyframes.copyKeyframes(source->m_blendingKeyframes);
    setBlendingKeyframes(WTF::move(blendingKeyframes));
}

static TimelineRangeOffset timelineRangeOffsetFromSpecifiedOffset(const BlendingKeyframe::Offset& specifiedOffset)
{
    auto name = Style::convertSingleAnimationRangeNameToRangeString(specifiedOffset.name);
    return TimelineRangeOffset { name, CSSNumericFactory::percent(specifiedOffset.value.value) };
}

auto KeyframeEffect::getKeyframes() -> Vector<ComputedKeyframe>
{
    // https://drafts.csswg.org/web-animations-1/#dom-keyframeeffectreadonly-getkeyframes

    if (RefPtr styleOriginatedAnimation = dynamicDowncast<StyleOriginatedAnimation>(animation()))
        styleOriginatedAnimation->flushPendingStyleChanges();

    updateComputedKeyframeOffsetsIfNeeded();

    Vector<ComputedKeyframe> computedKeyframes;

    if (!m_parsedKeyframes.isEmpty() || m_animationType == WebAnimationType::WebAnimation || !m_blendingKeyframes.containsAnimatableCSSProperty()) {
        for (size_t i = 0; i < m_parsedKeyframes.size(); ++i) {
            auto& parsedKeyframe = m_parsedKeyframes[i];
            ComputedKeyframe computedKeyframe { parsedKeyframe };
            for (auto& [cssPropertyId, stringValue] : computedKeyframe.styleStrings) {
                if (cssPropertyId == CSSPropertyCustom)
                    continue;
                if (auto cssValue = protect(parsedKeyframe.style)->getPropertyCSSValue(cssPropertyId))
                    stringValue = cssValue->cssText(CSS::defaultSerializationContext());
            }
            computedKeyframe.easing = protect(timingFunctionForKeyframeAtIndex(i))->cssText();
            computedKeyframes.append(WTF::move(computedKeyframe));
        }
        return computedKeyframes;
    }

    RefPtr target = m_target;
    CheckedPtr lastStyleChangeEventStyle = targetStyleable()->lastStyleChangeEventStyle();
    CheckedRef elementStyle = lastStyleChangeEventStyle ? *lastStyleChangeEventStyle : currentStyle();


    BlendingKeyframes computedBlendingKeyframes(m_blendingKeyframes.identifier());
    computedBlendingKeyframes.copyKeyframes(m_blendingKeyframes);

    // https://drafts.csswg.org/css-animations-2/#keyframes: the target's style completes the keyframes of a CSS animation. It does
    // not once the effect was taken off the animation, nor when the animation was cancelled because the target has no style.
    bool isCompletedByStyle = [&] {
        if (m_animationType != WebAnimationType::CSSAnimation)
            return true;
        RefPtr cssAnimation = dynamicDowncast<CSSAnimation>(animation());
        return cssAnimation && cssAnimation->owningElement() && !m_wasTakenOffCSSAnimation;
    }();

    if (isCompletedByStyle && (computedBlendingKeyframes.hasKeyframeNotUsingRangeOffset() || activeScrollTimeline()))
        computedBlendingKeyframes.fillImplicitKeyframes(*this, elementStyle);

    auto keyframeRules = [&]() -> const Vector<Ref<StyleRuleKeyframe>> {
        RefPtr cssAnimation = dynamicDowncast<CSSAnimation>(animation());
        if (!cssAnimation)
            return { };

        if (!m_target || !m_target->isConnected())
            return { };

        auto& backingStyleAnimation = cssAnimation->backingStyleAnimation();
        CheckedPtr styleScope = Style::Scope::forOrdinal(protect(*m_target), backingStyleAnimation.name().tryKeyframesName()->scopeOrdinal);
        if (!styleScope)
            return { };

        return protect(styleScope->resolver())->keyframeRulesForName(computedBlendingKeyframes.keyframesName(), backingStyleAnimation.timingFunction().value.ptr());
    }();

    auto matchingStyleRuleKeyframe = [&](const BlendingKeyframe& keyframe) -> StyleRuleKeyframe* {
        CheckedPtr cssAnimation = dynamicDowncast<CSSAnimation>(animation());
        if (!cssAnimation)
            return nullptr;

        auto& backingStyleAnimation = cssAnimation->backingStyleAnimation();
        auto defaultCompositeOperation = backingStyleAnimation.compositeOperation();
        RefPtr defaultTimingFunction = backingStyleAnimation.timingFunction().value.ptr();

        auto compositeOperation = keyframe.compositeOperation().value_or(defaultCompositeOperation);
        RefPtr<TimingFunction> timingFunction = keyframe.timingFunction();
        if (!timingFunction)
            timingFunction = defaultTimingFunction;

        auto compositeOperationForStyleRuleKeyframe = [&](Ref<StyleRuleKeyframe>& styleRuleKeyframe) {
            if (auto compositeOperationCSSValue = protect(styleRuleKeyframe->properties())->getPropertyCSSValue(CSSPropertyAnimationComposition)) {
                if (auto compositeOperation = toCompositeOperation(*compositeOperationCSSValue))
                    return *compositeOperation;
            }
            return defaultCompositeOperation;
        };

        auto timingFunctionForStyleRuleKeyframe = [&](Ref<StyleRuleKeyframe>& styleRuleKeyframe) -> RefPtr<const TimingFunction> {
            if (auto timingFunctionCSSValue = protect(styleRuleKeyframe->properties())->getPropertyCSSValue(CSSPropertyAnimationTimingFunction)) {
                if (auto timingFunction = Style::createTimingFunctionDeprecated(*timingFunctionCSSValue))
                    return timingFunction;
            }
            if (defaultTimingFunction)
                return defaultTimingFunction;
            return &CubicBezierTimingFunction::defaultTimingFunction();
        };

        auto& specifiedOffset = keyframe.specifiedOffset();
        StyleRuleKeyframe::Key key {
            Style::convertSingleAnimationRangeNameToCSSValueID(specifiedOffset.name),
            Style::toCSS(specifiedOffset.value, elementStyle),
        };

        for (auto& keyframeRule : keyframeRules) {
            if (compositeOperationForStyleRuleKeyframe(keyframeRule) != compositeOperation)
                continue;
            if (timingFunctionForStyleRuleKeyframe(keyframeRule) != timingFunction)
                continue;
            for (auto keyframeRuleKey : keyframeRule->keys()) {
                if (keyframeRuleKey == key)
                    return keyframeRule.ptr();
            }
        }
        return nullptr;
    };

    auto styleProperties = MutableStyleProperties::create();
    if (isCompletedByStyle && m_animationType == WebAnimationType::CSSAnimation && m_target->isConnected()) {
        auto matchingRules = protect(m_target->styleResolver())->pseudoStyleRulesForElement(target.get(), m_pseudoElementIdentifier, Style::Resolver::AllCSSRules);
        for (auto& matchedRule : matchingRules)
            styleProperties->mergeAndOverrideOnConflict(protect(matchedRule->properties()));
        if (RefPtr target = dynamicDowncast<StyledElement>(*m_target); target && !m_pseudoElementIdentifier) {
            if (RefPtr inlineProperties = target->inlineStyle())
                styleProperties->mergeAndOverrideOnConflict(*inlineProperties);
        }
    }

    Vector<ComputedKeyframe> computedKeyframesWithTimelineRangeOffset;
    Vector<ComputedKeyframe> computedKeyframesWithDoubleOffset;

    for (auto& keyframe : computedBlendingKeyframes) {
        CheckedRef style = *keyframe.style();
        RefPtr keyframeRule = matchingStyleRuleKeyframe(keyframe);

        ComputedKeyframe computedKeyframe;
        computedKeyframe.offset = [&] -> KeyframeOffset {
            if (keyframe.usesRangeOffset())
                return timelineRangeOffsetFromSpecifiedOffset(keyframe.specifiedOffset());
            return Style::evaluate<double>(keyframe.specifiedOffset().value);
        }();
        computedKeyframe.computedOffset = keyframe.offset();
        // For CSS transitions, all keyframes should return "linear" since the effect's global timing function applies.
        computedKeyframe.easing = is<CSSTransition>(animation()) ? "linear"_s : protect(timingFunctionForBlendingKeyframe(keyframe))->cssText();

        if (auto compositeOperation = keyframe.compositeOperation())
            computedKeyframe.composite = toCompositeOperationOrAuto(*compositeOperation);

        auto addPropertyToKeyframe = [&](CSSPropertyID cssPropertyId) {
            String styleString = emptyString();
            if (keyframeRule) {
                if (auto cssValue = protect(keyframeRule->properties())->getPropertyCSSValue(cssPropertyId)) {
                    if (!cssValue->hasSubstitutionFunctions())
                        styleString = protect(keyframeRule->properties())->getPropertyValue(cssPropertyId);
                }
            }
            if (styleString.isEmpty()) {
                if (auto cssValue = styleProperties->getPropertyCSSValue(cssPropertyId)) {
                    if (!cssValue->hasSubstitutionFunctions())
                        styleString = styleProperties->getPropertyValue(cssPropertyId);
                }
            }
            if (styleString.isEmpty())
                styleString = serializeComputedValue(style, cssPropertyId, *target, m_pseudoElementIdentifier);
            computedKeyframe.styleStrings.set(cssPropertyId, styleString);
        };

        auto addCustomPropertyToKeyframe = [&](const AtomString& customProperty) {
            String styleString = emptyString();
            if (keyframeRule) {
                if (auto cssValue = protect(keyframeRule->properties())->getCustomPropertyCSSValue(customProperty)) {
                    if (!cssValue->hasSubstitutionFunctions())
                        styleString = protect(keyframeRule->properties())->getCustomPropertyValue(customProperty);
                }
            }
            if (styleString.isEmpty()) {
                if (auto cssValue = styleProperties->getCustomPropertyCSSValue(customProperty)) {
                    if (!cssValue->hasSubstitutionFunctions())
                        styleString = styleProperties->getCustomPropertyValue(customProperty);
                }
            }
            if (styleString.isEmpty()) {
                if (RefPtr cssValue = style->customPropertyValue(customProperty))
                    styleString = cssValue->propertyValueSerialization(CSS::defaultSerializationContext(), style);
            }
            computedKeyframe.customStyleStrings.set(customProperty, styleString);
        };

        for (auto property : keyframe.properties()) {
            WTF::switchOn(property,
                [&] (CSSPropertyID cssProperty) {
                    addPropertyToKeyframe(cssProperty);
                },
                [&] (const AtomString& customProperty) {
                    if (m_animationType != WebAnimationType::CSSAnimation)
                        addCustomPropertyToKeyframe(customProperty);
                }
            );
        }

        // FIXME: this is so that we mimic the Chrome behavior since this isn't
        // spec'd out, but it makes little sense to me. Items ought to be sorted
        // by computed offset just like BlendingKeyframes would organize its keyframes.
        // https://github.com/w3c/csswg-drafts/issues/11467
        if (std::holds_alternative<double>(computedKeyframe.offset))
            computedKeyframesWithDoubleOffset.append(WTF::move(computedKeyframe));
        else
            computedKeyframesWithTimelineRangeOffset.append(WTF::move(computedKeyframe));
    }

    computedKeyframes.appendVector(WTF::move(computedKeyframesWithDoubleOffset));
    computedKeyframes.appendVector(WTF::move(computedKeyframesWithTimelineRangeOffset));

    return computedKeyframes;
}

void KeyframeEffect::recomputeKeyframesAtNextOpportunity()
{
    clearBlendingKeyframes();
    invalidate();
}

void KeyframeEffect::customPropertyRegistrationDidChange(const AtomString& customProperty)
{
    // If the registration of a custom property is changed, we should recompute keyframes
    // at the next opportunity as the initial value, inherited value, etc. could have changed.
    if (!m_blendingKeyframes.properties().contains(customProperty))
        return;

    // The keyframes of a transition are the two styles it was started with, and nothing computes them again. If the values
    // of the element mean something else now, its next style change event cancels or replaces the transition.
    if (is<CSSTransition>(animation()))
        return;

    clearBlendingKeyframes();
    invalidate();
}

static BlendingKeyframe::Offset specifiedOffsetForParsedKeyframe(const KeyframeEffect::ParsedKeyframe& keyframe)
{
    if (auto* timelineRangeOffset = std::get_if<TimelineRangeOffset>(&keyframe.offset)) {
        auto rangeName = Style::convertRangeStringToSingleTimelineRangeName(timelineRangeOffset->rangeName);
        RefPtr offsetUnitValue = dynamicDowncast<CSSUnitValue>(timelineRangeOffset->offset);
        ASSERT(offsetUnitValue && offsetUnitValue->unitEnum() == CSSUnitType::CSS_PERCENTAGE);
        return { rangeName, Style::Percentage<> { offsetUnitValue->value() } };
    }

    ASSERT(!std::isnan(keyframe.computedOffset));
    return Style::Percentage<> { keyframe.computedOffset * 100.0 };
}

void KeyframeEffect::updateBlendingKeyframes(Style::ComputedStyle& elementStyle, const Style::ResolutionContext& resolutionContext)
{
    updateComputedKeyframeOffsetsIfNeeded();

    if (!m_blendingKeyframes.isEmpty() || !m_target)
        return;

    BlendingKeyframes blendingKeyframes(m_blendingKeyframes.identifier());
    Ref styleResolver = protect(m_target)->styleResolver();

    for (auto& keyframe : m_parsedKeyframes) {
        BlendingKeyframe blendingKeyframe(specifiedOffsetForParsedKeyframe(keyframe), nullptr);
        blendingKeyframe.setTimingFunction(protect(keyframe.timingFunction)->clone());

        switch (keyframe.composite) {
        case CompositeOperationOrAuto::Replace:
            blendingKeyframe.setCompositeOperation(CompositeOperation::Replace);
            break;
        case CompositeOperationOrAuto::Add:
            blendingKeyframe.setCompositeOperation(CompositeOperation::Add);
            break;
        case CompositeOperationOrAuto::Accumulate:
            blendingKeyframe.setCompositeOperation(CompositeOperation::Accumulate);
            break;
        case CompositeOperationOrAuto::Auto:
            break;
        }

        auto keyframeRule = StyleRuleKeyframe::create(protect(keyframe.style)->immutableCopyIfNeeded());
        blendingKeyframe.setStyle(styleResolver->styleForKeyframe(protect(*m_target), elementStyle, resolutionContext, keyframeRule.get(), blendingKeyframe));
        blendingKeyframes.insert(WTF::move(blendingKeyframe));
        blendingKeyframes.updatePropertiesMetadata(protect(keyframeRule->properties()));
    }

    setBlendingKeyframes(WTF::move(blendingKeyframes));
}

const HashSet<AnimatableCSSProperty>& KeyframeEffect::animatedProperties()
{
    if (!m_blendingKeyframes.isEmpty())
        return m_blendingKeyframes.properties();

    if (m_animatedProperties.isEmpty()) {
        for (auto& keyframe : m_parsedKeyframes) {
            for (auto keyframeCustomProperty : keyframe.customStyleStrings.keys())
                m_animatedProperties.add(keyframeCustomProperty);
            for (auto keyframeProperty : keyframe.styleStrings.keys())
                m_animatedProperties.add(keyframeProperty);
        }
    }

    return m_animatedProperties;
}

bool KeyframeEffect::animatesProperty(const AnimatableCSSProperty& property) const
{
    if (!m_blendingKeyframes.isEmpty())
        return m_blendingKeyframes.containsProperty(property);

    return WTF::switchOn(property,
        [&](CSSPropertyID cssProperty) {
            return m_parsedKeyframes.findIf([&](const auto& keyframe) {
                for (auto keyframeProperty : keyframe.styleStrings.keys()) {
                    if (keyframeProperty == cssProperty)
                        return true;
                }
                return false;
            });
        },
        [&](const AtomString& customProperty) {
            return m_parsedKeyframes.findIf([&](const auto& keyframe) {
                for (auto keyframeProperty : keyframe.customStyleStrings.keys()) {
                    if (keyframeProperty == customProperty)
                        return true;
                }
                return false;
            });
        }) != notFound;
}

bool KeyframeEffect::forceLayoutIfNeeded()
{
    if (!m_needsForcedLayout || !m_target)
        return false;

    auto target = targetStyleable();
    return target && AnimationRenderServices::singleton().forceLayout(*target);
}


void KeyframeEffect::clearBlendingKeyframes()
{
    m_animationType = WebAnimationType::WebAnimation;
    m_blendingKeyframes.clear();
}

void KeyframeEffect::setBlendingKeyframes(BlendingKeyframes&& blendingKeyframes)
{
    CanBeAcceleratedMutationScope mutationScope(this);

    m_blendingKeyframes = WTF::move(blendingKeyframes);
    m_animatedProperties.clear();

    m_needsComputedKeyframeOffsetsUpdate = true;

    computedNeedsForcedLayout();
    computeStackingContextImpact();
    computeAcceleratedPropertiesState();
    computeSomeKeyframesUseStepsOrLinearTimingFunctionWithPoints();
    computeHasImplicitKeyframeForAcceleratedProperty();
    computeHasKeyframeComposingAcceleratedProperty();
    computeHasAcceleratedPropertyOverriddenByCascadeProperty();
    computeHasReferenceFilter();
    computeHasSizeDependentTransform();
    computeAnimationIsAcceleratedAndAffectsAnchorGeometry();
    analyzeAcceleratedProperties();

    checkForMatchingTransformFunctionLists();

    updateAcceleratedAnimationIfNecessary();
}

void KeyframeEffect::analyzeAcceleratedProperties()
{
    m_acceleratedProperties.clear();
    m_acceleratedPropertiesWithImplicitKeyframe.clear();

    ASSERT(document());
    auto& settings = document()->settings();
    for (auto& property : m_blendingKeyframes.properties()) {
        if (!Style::Interpolation::isAccelerated(property, settings))
            continue;
        m_acceleratedProperties.add(property);
        if (m_blendingKeyframes.hasImplicitKeyframeForProperty(property))
            m_acceleratedPropertiesWithImplicitKeyframe.add(property);
    }
}

void KeyframeEffect::checkForMatchingTransformFunctionLists()
{
    if (m_blendingKeyframes.size() < 2 || !m_blendingKeyframes.containsProperty(CSSPropertyTransform)) {
        m_transformFunctionListsMatchPrefix = 0;
        return;
    }

    TransformOperationsSharedPrimitivesPrefix<Style::TransformFunctionType> prefix;
    for (const auto& keyframe : m_blendingKeyframes)
        prefix.update(keyframe.style()->transform());

    m_transformFunctionListsMatchPrefix = prefix.primitives().size();
}

std::optional<unsigned> KeyframeEffect::transformFunctionListPrefix() const
{
    auto isTransformFunctionListsMatchPrefixRelevant = [&]() {
#if ENABLE(THREADED_ANIMATIONS)
        if (canHaveAcceleratedRepresentation()) {
            // The prefix is only relevant if the animation is fully replaced.
            if (m_compositeOperation != CompositeOperation::Replace || m_hasKeyframeComposingAcceleratedProperty)
                return false;
        }
#endif
        // The CoreAnimation animation code can only use direct function interpolation when all keyframes share the same
        // prefix of shared transform function primitives, whereas software animations simply calls blend(...) which can do
        // direct interpolation based on the function list of any two particular keyframes. The prefix serves as a way to
        // make sure that the results of blend(...) can be made to return the same results as rendered by the hardware
        // animation code.
        return !preventsAcceleration();
    };

    return isTransformFunctionListsMatchPrefixRelevant() ? std::optional<unsigned>(m_transformFunctionListsMatchPrefix) : std::nullopt;
}

void KeyframeEffect::computeStyleOriginatedAnimationBlendingKeyframes(const Style::ComputedStyle* oldStyle, const Style::ComputedStyle& newStyle, const Style::ResolutionContext& resolutionContext)
{
    ASSERT(is<StyleOriginatedAnimation>(animation()));
    if (is<CSSAnimation>(animation()))
        computeCSSAnimationBlendingKeyframes(newStyle, resolutionContext);
    else if (is<CSSTransition>(animation())) {
        ASSERT(oldStyle);
        computeCSSTransitionBlendingKeyframes(*oldStyle, newStyle);
    }
}

void KeyframeEffect::computeCSSAnimationBlendingKeyframes(const Style::ComputedStyle& unanimatedStyle, const Style::ResolutionContext& resolutionContext)
{
    ASSERT(document());

    auto& backingStyleAnimation = downcast<CSSAnimation>(*animation()).backingStyleAnimation();

    // NOTE: A CSSAnimation is always constructed with a backing Style::Animation that has a valid, non-none, name.
    auto backingStyleAnimationName = backingStyleAnimation.name().tryKeyframesName();

    BlendingKeyframes blendingKeyframes(AtomString { backingStyleAnimationName->name });
    if (m_target) {
        Style::resolveTreeScopedReference(protect(*m_target), *backingStyleAnimationName, [&](const Style::Scope& scope, const Style::ScopedName&) {
            ASSERT(scope.resolverIfExists());
            return protect(scope.resolverIfExists())->keyframeStylesForAnimation(protect(*m_target), unanimatedStyle, resolutionContext, blendingKeyframes, backingStyleAnimation.timingFunction().value.ptr());
        });

        // Ensure resource loads for all the frames.
        for (auto& keyframe : blendingKeyframes) {
            if (CheckedPtr style = const_cast<Style::ComputedStyle*>(keyframe.style()))
                Style::loadPendingResources(*style, protect(*document()), m_target.get());
        }
    }

    m_animationType = WebAnimationType::CSSAnimation;
    setBlendingKeyframes(WTF::move(blendingKeyframes));
}

void KeyframeEffect::computeCSSTransitionBlendingKeyframes(const Style::ComputedStyle& oldStyle, const Style::ComputedStyle& newStyle)
{
    using namespace CSS::Literals;

    ASSERT(document());

    if (m_blendingKeyframes.size())
        return;

    auto property = protect(downcast<CSSTransition>(animation()))->property();

    auto toStyle = Style::ComputedStyle::clonePtr(newStyle);
    if (m_target)
        Style::loadPendingResources(*toStyle, protect(*document()), m_target.get());

    BlendingKeyframes blendingKeyframes(m_blendingKeyframes.identifier());

    BlendingKeyframe fromBlendingKeyframe(0_css_percentage, Style::ComputedStyle::clonePtr(oldStyle));
    fromBlendingKeyframe.addProperty(property);
    blendingKeyframes.insert(WTF::move(fromBlendingKeyframe));

    BlendingKeyframe toBlendingKeyframe(100_css_percentage, WTF::move(toStyle));
    toBlendingKeyframe.addProperty(property);
    blendingKeyframes.insert(WTF::move(toBlendingKeyframe));

    m_animationType = WebAnimationType::CSSTransition;
    setBlendingKeyframes(WTF::move(blendingKeyframes));
}

void KeyframeEffect::computedNeedsForcedLayout()
{
    m_needsForcedLayout = [&]() {
        if (is<CSSTransition>(animation()))
            return false;
        return m_blendingKeyframes.hasWidthDependentTransform() || m_blendingKeyframes.hasHeightDependentTransform();
    }();
}

void KeyframeEffect::computeStackingContextImpact()
{
    m_triggersStackingContext = false;
    for (auto property : m_blendingKeyframes.properties()) {
        if (std::holds_alternative<CSSPropertyID>(property) && Style::WillChangeAnimatableFeature::propertyCreatesStackingContext(std::get<CSSPropertyID>(property))) {
            m_triggersStackingContext = true;
            break;
        }
    }
}

void KeyframeEffect::updateIsAssociatedWithProgressBasedTimeline()
{
    auto wasAssociatedWithProgressBasedTimeline = m_isAssociatedWithProgressBasedTimeline;

    m_isAssociatedWithProgressBasedTimeline = [&] {
        if (auto* animation = this->animation()) {
            if (auto* timeline = animation->timeline())
                return timeline->isProgressBased();
        }
        return false;
    }();

    if (wasAssociatedWithProgressBasedTimeline != m_isAssociatedWithProgressBasedTimeline)
        updateAcceleratedAnimationIfNecessary();
}

void KeyframeEffect::animationTimelineDidChange()
{
    AnimationEffect::animationTimelineDidChange();

    updateIsAssociatedWithProgressBasedTimeline();

    updateEffectStackMembership();

    m_needsComputedKeyframeOffsetsUpdate = true;
}

void KeyframeEffect::animationRelevancyDidChange()
{
    updateEffectStackMembership();
}

void KeyframeEffect::updateEffectStackMembership()
{
    auto target = targetStyleable();
    if (!target)
        return;

    bool isRelevant = animation() && animation()->isRelevant();
    if (isRelevant && !m_inTargetEffectStack)
        target->ensureKeyframeEffectStack().addEffect(*this);
    else if (!isRelevant && m_inTargetEffectStack)
        target->ensureKeyframeEffectStack().removeEffect(*this);
}

void KeyframeEffect::setAnimation(WebAnimation* animation)
{
    bool animationChanged = animation != this->animation();
    RefPtr previousCSSAnimation = dynamicDowncast<CSSAnimation>(this->animation());

    AnimationEffect::setAnimation(animation);

    if (!animationChanged)
        return;

    if (m_animationType == WebAnimationType::CSSAnimation) {
        if (previousCSSAnimation)
            keepKeyframesOfCSSAnimation(*previousCSSAnimation);
        else if (!m_wasTakenOffCSSAnimation)
            clearBlendingKeyframes();
    }
    updateEffectStackMembership();

    updateIsAssociatedWithProgressBasedTimeline();
}

// The effect leaves its CSS animation and takes its keyframes with it. What the animation's style said for all of them is
// written into each.
void KeyframeEffect::keepKeyframesOfCSSAnimation(const CSSAnimation& cssAnimation)
{
    m_wasTakenOffCSSAnimation = true;

    RefPtr defaultTimingFunction = cssAnimation.backingStyleAnimation().timingFunction().value.ptr();
    BlendingKeyframes blendingKeyframes(m_blendingKeyframes.identifier());
    for (auto& keyframe : m_blendingKeyframes) {
        auto copy = keyframe;
        if (!copy.timingFunction())
            copy.setTimingFunction(defaultTimingFunction->clone());
        blendingKeyframes.insert(WTF::move(copy));
    }
    setBlendingKeyframes(WTF::move(blendingKeyframes));
}

const std::optional<const Styleable> KeyframeEffect::targetStyleable() const
{
    if (m_target)
        return Styleable(*m_target, m_pseudoElementIdentifier);
    return std::nullopt;
}

bool KeyframeEffect::targetsPseudoElement() const
{
    return m_target.get() && m_pseudoElementIdentifier;
}

void KeyframeEffect::setTarget(RefPtr<Element>&& newTarget)
{
    if (m_target == newTarget)
        return;

    auto& previousTargetStyleable = targetStyleable();
    RefPtr<Element> protector;
    if (previousTargetStyleable)
        protector = previousTargetStyleable->element;
    m_target = WTF::move(newTarget);
    didChangeTargetStyleable(previousTargetStyleable);
}

const String KeyframeEffect::pseudoElement() const
{
    // https://drafts.csswg.org/web-animations/#dom-keyframeeffect-pseudoelement

    // The target pseudo-selector. null if this effect has no effect target or if the effect target is an element (i.e. not a pseudo-element).
    // When the effect target is a pseudo-element, this specifies the pseudo-element selector (e.g. ::before).
    if (targetsPseudoElement())
        return pseudoElementIdentifierAsString(m_pseudoElementIdentifier);
    return { };
}

ExceptionOr<void> KeyframeEffect::setPseudoElement(const String& pseudoElement)
{
    // https://drafts.csswg.org/web-animations-1/#dom-keyframeeffect-pseudoelement
    auto [parsed, pseudoElementIdentifier] = pseudoElementIdentifierFromString(pseudoElement, protect(document()));
    if (!parsed)
        return Exception { ExceptionCode::SyntaxError, "Parsing pseudo-element selector failed"_s };

    if (m_pseudoElementIdentifier == pseudoElementIdentifier)
        return { };

    auto& previousTargetStyleable = targetStyleable();
    m_pseudoElementIdentifier = pseudoElementIdentifier;
    didChangeTargetStyleable(previousTargetStyleable);

    return { };
}

void KeyframeEffect::didChangeTargetStyleable(const std::optional<const Styleable>& previousTargetStyleable)
{
    auto newTargetStyleable = targetStyleable();

    if (RefPtr effectAnimation = animation())
        effectAnimation->effectTargetDidChange(previousTargetStyleable, newTargetStyleable);

    clearBlendingKeyframes();

    // We need to invalidate the effect now that the target has changed
    // to ensure the effect's styles are applied to the new target right away.
    invalidate();

    // Likewise, we need to invalidate styles on the previous target so that
    // any animated styles are removed immediately.
    invalidateElement(previousTargetStyleable);

#if ENABLE(THREADED_ANIMATIONS)
    StackMembershipMutationScope stackMembershipMutationScope(*this);
#endif

    if (previousTargetStyleable)
        previousTargetStyleable->ensureKeyframeEffectStack().removeEffect(*this);

    if (newTargetStyleable)
        newTargetStyleable->ensureKeyframeEffectStack().addEffect(*this);
}

OptionSet<AnimationImpact> KeyframeEffect::apply(Style::ComputedStyle& targetStyle, const Style::ResolutionContext& resolutionContext, EndpointInclusiveActiveInterval endpointInclusiveActiveInterval)
{
    OptionSet<AnimationImpact> impact;
    if (!m_target)
        return impact;

    updateBlendingKeyframes(targetStyle, resolutionContext);

    auto computedTiming = getComputedTiming(UseCachedCurrentTime::Yes, endpointInclusiveActiveInterval);

    if (m_phaseAtLastApplication != computedTiming.phase) {
        m_phaseAtLastApplication = computedTiming.phase;
        impact.add(AnimationImpact::RequiresRecomposite);
    }

    if (!computedTiming.progress)
        return impact;

    ASSERT(computedTiming.currentIteration);
    setAnimatedPropertiesInStyle(targetStyle, computedTiming);
    return impact;
}

bool KeyframeEffect::isRunningAccountingForSuspension() const
{
    RefPtr animation = this->animation();
    if (!animation)
        return false;
    if (animation->isSuspended())
        return false;
    return m_isAssociatedWithProgressBasedTimeline || animation->playState() == WebAnimation::PlayState::Running;
}

bool KeyframeEffect::isRunningAccelerated() const
{
#if ENABLE(THREADED_ANIMATIONS)
    // Effects that have an accelerated representation are considered to be running
    // provided they have at least one animated property.
    if (canHaveAcceleratedRepresentation())
        return m_acceleratedRepresentation && !m_acceleratedRepresentation->animatedProperties().isEmpty() && isRunningAccountingForSuspension();
#endif
    return m_runningAccelerated == RunningAccelerated::Yes;
}

bool KeyframeEffect::isAboutToRunAccelerated() const
{
#if ENABLE(THREADED_ANIMATIONS)
    // Effects that have an accelerated representation cannot be about to run accelerated since
    // they are either running or were considered for running but failed to be accelerated.
    if (canHaveAcceleratedRepresentation())
        return !m_acceleratedRepresentation && m_inTargetEffectStack && canBeAccelerated() && isRunningAccountingForSuspension();
#endif
    // FIXME: This ignores the fact that some timing functions can prevent acceleration.
    return m_acceleratedPropertiesState != AcceleratedProperties::None && m_lastRecordedAcceleratedAction != AcceleratedAction::Stop;
}

bool KeyframeEffect::isCurrentlyAffectingProperty(CSSPropertyID property, Accelerated accelerated) const
{
    if (accelerated == Accelerated::Yes && !isRunningAccelerated() && !isAboutToRunAccelerated())
        return false;

    if (!m_blendingKeyframes.properties().contains(property))
        return false;

    if (m_pseudoElementIdentifier && m_pseudoElementIdentifier->type == PseudoElementType::Marker && !Style::isValidMarkerStyleProperty(property))
        return false;

    return m_phaseAtLastApplication == AnimationEffectPhase::Active;
}

bool KeyframeEffect::isRunningAcceleratedAnimationForProperty(CSSPropertyID property) const
{
    if (!isRunningAccelerated())
        return false;

    ASSERT(document());
    return Style::Interpolation::isAccelerated(property, document()->settings()) && m_blendingKeyframes.properties().contains(property);
}

bool KeyframeEffect::isRunningAcceleratedTransformRelatedAnimation() const
{
    return isRunningAccelerated() && animatablePropertiesContainTransformRelatedProperty(m_blendingKeyframes.properties());
}

void KeyframeEffect::invalidate()
{
    LOG_WITH_STREAM(Animations, stream << "KeyframeEffect::invalidate on element " << ValueOrNull(m_target.get()));
    invalidateElement(targetStyleable());
}

void KeyframeEffect::computeAcceleratedPropertiesState()
{
    bool hasSomeAcceleratedProperties = false;
    bool hasSomeUnacceleratedProperties = false;

    if (RefPtr document = this->document()) {
        auto& settings = document->settings();
        auto isMarker = m_pseudoElementIdentifier && m_pseudoElementIdentifier->type == PseudoElementType::Marker;

        auto isAcceleratedProperty = [&](AnimatableCSSProperty property) {
            if (isMarker && std::holds_alternative<CSSPropertyID>(property) && !Style::isValidMarkerStyleProperty(std::get<CSSPropertyID>(property)))
                return false;
            return Style::Interpolation::isAccelerated(property, settings);
        };

        for (auto property : m_blendingKeyframes.properties()) {
            // If any animated property can be accelerated, then the animation should run accelerated.
            if (isAcceleratedProperty(property))
                hasSomeAcceleratedProperties = true;
            else
                hasSomeUnacceleratedProperties = true;
            if (hasSomeAcceleratedProperties && hasSomeUnacceleratedProperties)
                break;
        }
    }

    if (!hasSomeAcceleratedProperties)
        m_acceleratedPropertiesState = AcceleratedProperties::None;
    else if (hasSomeUnacceleratedProperties)
        m_acceleratedPropertiesState = AcceleratedProperties::Some;
    else
        m_acceleratedPropertiesState = AcceleratedProperties::All;
}

static bool NODELETE isLinearTimingFunctionWithPoints(const TimingFunction* timingFunction)
{
    auto* linearTimingFunction = dynamicDowncast<LinearTimingFunction>(timingFunction);
    return linearTimingFunction && !linearTimingFunction->points().isEmpty();
}

void KeyframeEffect::computeSomeKeyframesUseStepsOrLinearTimingFunctionWithPoints()
{
    m_someKeyframesUseStepsTimingFunction = false;
    m_someKeyframesUseLinearTimingFunctionWithPoints = false;

    // If we're dealing with a CSS Animation and it specifies a default steps() or linear() timing function,
    // we need to check that any of the specified keyframes either does not have an explicit timing
    // function or specifies an explicit steps() or linear() timing function.
    if (RefPtr cssAnimation = dynamicDowncast<CSSAnimation>(animation())) {
        RefPtr defaultTimingFunction = cssAnimation->backingStyleAnimation().timingFunction().value.ptr();
        auto defaultTimingFunctionIsSteps = is<StepsTimingFunction>(defaultTimingFunction);
        auto defaultTimingFunctionIsLinearWithPoints = isLinearTimingFunctionWithPoints(defaultTimingFunction.get());
        if (defaultTimingFunctionIsSteps || defaultTimingFunctionIsLinearWithPoints) {
            for (auto& keyframe : m_blendingKeyframes) {
                RefPtr timingFunction = keyframe.timingFunction();
                if (defaultTimingFunctionIsSteps && !m_someKeyframesUseStepsTimingFunction)
                    m_someKeyframesUseStepsTimingFunction = !timingFunction || is<StepsTimingFunction>(timingFunction);
                else if (defaultTimingFunctionIsLinearWithPoints && !m_someKeyframesUseLinearTimingFunctionWithPoints)
                    m_someKeyframesUseLinearTimingFunctionWithPoints = !timingFunction || isLinearTimingFunctionWithPoints(timingFunction.get());
                if (defaultTimingFunctionIsSteps == m_someKeyframesUseStepsTimingFunction && defaultTimingFunctionIsLinearWithPoints == m_someKeyframesUseLinearTimingFunctionWithPoints)
                    break;
            }
            return;
        }
    }

    // For any other type of animation, we just need to check whether any of the keyframes specify
    // an explicit steps() or linear() timing function.
    for (auto& keyframe : m_blendingKeyframes) {
        RefPtr timingFunction = keyframe.timingFunction();
        if (!m_someKeyframesUseStepsTimingFunction && is<StepsTimingFunction>(timingFunction))
            m_someKeyframesUseStepsTimingFunction = true;
        if (!m_someKeyframesUseLinearTimingFunctionWithPoints && isLinearTimingFunctionWithPoints(timingFunction.get()))
            m_someKeyframesUseLinearTimingFunctionWithPoints = true;
        if (m_someKeyframesUseStepsTimingFunction && m_someKeyframesUseLinearTimingFunctionWithPoints)
            return;
    }
}

void KeyframeEffect::getAnimatedStyle(std::unique_ptr<Style::ComputedStyle>& animatedStyle)
{
    auto target = targetStyleable();
    CheckedPtr boxStyle = target ? AnimationRenderServices::singleton().boxStyle(*target) : nullptr;
    if (!boxStyle || !animation())
        return;

    // In case we are running accelerated, we want to use a live, non-cached current time so that any geometry
    // computation that may rely on this computed style has the most current information. Indeed, when using
    // accelerated effects, we may not update animations in WebCore and thus will fail to have a meaningful
    // cached current time.
    auto useCachedCurrentTime = isRunningAccelerated() ? UseCachedCurrentTime::No : UseCachedCurrentTime::Yes;
    auto computedTiming = getComputedTiming(useCachedCurrentTime);
    LOG_WITH_STREAM(Animations, stream << "KeyframeEffect " << this << " getAnimatedStyle - progress " << computedTiming.progress);
    if (!computedTiming.progress)
        return;

    if (!animatedStyle) {
        if (CheckedPtr style = target->lastStyleChangeEventStyle())
            animatedStyle = Style::ComputedStyle::clonePtr(*style);
        else
            animatedStyle = Style::ComputedStyle::clonePtr(*boxStyle);
    }

    ASSERT(computedTiming.currentIteration);
    setAnimatedPropertiesInStyle(*animatedStyle.get(), computedTiming);
}

void KeyframeEffect::setAnimatedPropertiesInStyle(Style::ComputedStyle& targetStyle, const ComputedEffectTiming& computedTiming) const
{
    using namespace CSS::Literals;

    ASSERT(computedTiming.progress);
    ASSERT(computedTiming.currentIteration);

    auto iterationProgress = *computedTiming.progress;
    auto currentIteration = *computedTiming.currentIteration;
    auto before = computedTiming.before;

    auto& properties = m_blendingKeyframes.properties();

    // In the case of CSS Transitions we already know that there are only two keyframes, one where offset=0 and one where offset=1,
    // and only a single CSS property so we can simply blend based on the style available on those keyframes with the provided iteration
    // progress which already accounts for the transition's timing function.
    if (m_animationType == WebAnimationType::CSSTransition) {
        ASSERT(properties.size() == 1);
        Style::Interpolation::interpolate(*properties.begin(), targetStyle, *m_blendingKeyframes[0].style(), *m_blendingKeyframes[1].style(), iterationProgress, m_compositeOperation, *this);
        return;
    }

    // 4.4.3. The effect value of a keyframe effect
    // https://drafts.csswg.org/web-animations-1/#the-effect-value-of-a-keyframe-animation-effect
    //
    // The effect value of a single property referenced by a keyframe effect as one of its target properties,
    // for a given iteration progress, current iteration and underlying value is calculated as follows.

    if (m_blendingKeyframes.isEmpty())
        return;

    BlendingKeyframe propertySpecificKeyframeWithZeroOffset(0_css_percentage, Style::ComputedStyle::clonePtr(targetStyle));
    BlendingKeyframe propertySpecificKeyframeWithOneOffset(100_css_percentage, Style::ComputedStyle::clonePtr(targetStyle));

    for (auto property : properties) {
        auto interval = interpolationKeyframes(property, iterationProgress, propertySpecificKeyframeWithZeroOffset, propertySpecificKeyframeWithOneOffset);
        if (interval.endpoints.isEmpty())
            continue;

        auto* startBlendingKeyframe = dynamicDowncast<BlendingKeyframe>(interval.endpoints.first());
        auto* endBlendingKeyframe = dynamicDowncast<BlendingKeyframe>(interval.endpoints.last());

        if (!startBlendingKeyframe || !endBlendingKeyframe) {
            ASSERT_NOT_REACHED();
            continue;
        }

        auto startKeyframeStyle = Style::ComputedStyle::clone(*startBlendingKeyframe->style());
        auto endKeyframeStyle = Style::ComputedStyle::clone(*endBlendingKeyframe->style());

        KeyframeInterpolation::CompositionCallback composeProperty = [&] (const KeyframeInterpolation::Keyframe& keyframe, CompositeOperation compositeOperation) {
            auto* blendingKeyframe = dynamicDowncast<BlendingKeyframe>(keyframe);
            if (!blendingKeyframe) {
                ASSERT_NOT_REACHED();
                return;
            }

            if (blendingKeyframe->offset() == startBlendingKeyframe->offset())
                Style::Interpolation::interpolate(property, startKeyframeStyle, targetStyle, *blendingKeyframe->style(), 1, compositeOperation, *this);
            else
                Style::Interpolation::interpolate(property, endKeyframeStyle, targetStyle, *blendingKeyframe->style(), 1, compositeOperation, *this);
        };

        KeyframeInterpolation::AccumulationCallback accumulateProperty = [&](const KeyframeInterpolation::Keyframe& keyframe) {
            auto* blendingKeyframe = dynamicDowncast<BlendingKeyframe>(keyframe);
            if (!blendingKeyframe) {
                ASSERT_NOT_REACHED();
                return;
            }

            if (blendingKeyframe->offset() == startBlendingKeyframe->offset())
                Style::Interpolation::interpolate(property, startKeyframeStyle, *endBlendingKeyframe->style(), startKeyframeStyle, 1, CompositeOperation::Accumulate, *this);
            else
                Style::Interpolation::interpolate(property, endKeyframeStyle, *endBlendingKeyframe->style(), endKeyframeStyle, 1, CompositeOperation::Accumulate, *this);
        };

        KeyframeInterpolation::InterpolationCallback interpolateProperty = [&](double intervalProgress, double currentIteration, IterationCompositeOperation iterationCompositeOperation) {
            Style::Interpolation::interpolate(property, targetStyle, startKeyframeStyle, endKeyframeStyle, intervalProgress, CompositeOperation::Replace, iterationCompositeOperation, currentIteration, *this);
        };

        KeyframeInterpolation::RequiresInterpolationForAccumulativeIterationCallback requiresInterpolationForAccumulativeIterationCallback = [&]() {
            return Style::Interpolation::requiresInterpolationForAccumulativeIteration(property, startKeyframeStyle, endKeyframeStyle, *this);
        };

        interpolateKeyframes(property, interval, iterationProgress, currentIteration, iterationDuration(), before, composeProperty, accumulateProperty, interpolateProperty, requiresInterpolationForAccumulativeIterationCallback);
    }

    // In case one of the animated properties has its value set to "inherit" in one of the keyframes,
    // let's mark the resulting animated style as having an explicitly inherited property such that
    // a future style update accounts for this in a future call to TreeResolver::determineResolutionType().
    if (m_blendingKeyframes.hasExplicitlyInheritedKeyframeProperty())
        targetStyle.setHasExplicitlyInheritedProperties();
}

const TimingFunction* KeyframeEffect::timingFunctionForBlendingKeyframe(const BlendingKeyframe& keyframe) const
{
    if (RefPtr styleOriginatedAnimation = dynamicDowncast<StyleOriginatedAnimation>(animation())) {
        // If we're dealing with a CSS Animation, the timing function is specified either on the keyframe itself.
        if (is<CSSAnimation>(styleOriginatedAnimation)) {
            if (auto* timingFunction = keyframe.timingFunction())
                return timingFunction;
        }

        // Failing that, or for a CSS Transition, the timing function is inherited from the backing Animation object.
        return styleOriginatedAnimation->backingAnimationTimingFunction();
    }

    return keyframe.timingFunction();
}

const TimingFunction* KeyframeEffect::timingFunctionForKeyframeAtIndex(size_t index) const
{
    if (!m_parsedKeyframes.isEmpty()) {
        if (index >= m_parsedKeyframes.size())
            return nullptr;
        return m_parsedKeyframes[index].timingFunction.get();
    }

    if (index >= m_blendingKeyframes.size())
        return nullptr;
    return timingFunctionForBlendingKeyframe(m_blendingKeyframes[index]);
}

bool KeyframeEffect::canBeAccelerated() const
{
    return canBeAccelerated(AccountForTimelineAccelerationAbility::Yes);
}

bool KeyframeEffect::canBeAccelerated(AccountForTimelineAccelerationAbility accountForTimelineAccelerationAbility) const
{
    if (!animation() || !animation()->timeline() || animation()->isSkippedContentAnimation())
        return false;

    if (m_acceleratedPropertiesState == AcceleratedProperties::None)
        return false;

    if (m_hasAcceleratedPropertyOverriddenByCascadeProperty)
        return false;

    if (m_hasReferenceFilter)
        return false;

    if (m_animationIsAcceleratedAndAffectsAnchorGeometry)
        return false;

    if (m_animatesSizeAndSizeDependentTransform)
        return false;

    if (m_blendingKeyframes.hasDiscreteTransformInterval())
        return false;

    if (!m_needsComputedKeyframeOffsetsUpdate && m_blendingKeyframes.hasKeyframeWithUnresolvedComputedOffset())
        return false;

    if (RefPtr document = this->document()) {
        if (document->quirks().shouldPreventKeyframeEffectAcceleration(*this))
            return false;
    }

#if ENABLE(THREADED_ANIMATIONS)
    if (canHaveAcceleratedRepresentation())
        return !animation()->pending() && (accountForTimelineAccelerationAbility == AccountForTimelineAccelerationAbility::No || animation()->timeline()->canBeAccelerated());
#else
    UNUSED_PARAM(accountForTimelineAccelerationAbility);
#endif

    if (m_isAssociatedWithProgressBasedTimeline)
        return false;

#if USE(CA)
    if (m_someKeyframesUseStepsTimingFunction || is<StepsTimingFunction>(timingFunction()))
        return false;

    if (m_someKeyframesUseLinearTimingFunctionWithPoints || isLinearTimingFunctionWithPoints(timingFunction()))
        return false;
#endif

    if (m_compositeOperation != CompositeOperation::Replace)
        return false;

    if (m_hasKeyframeComposingAcceleratedProperty)
        return false;

    return true;
}

bool KeyframeEffect::animatesMotionPath() const
{
    return animatesProperty(CSSPropertyOffsetAnchor)
        || animatesProperty(CSSPropertyOffsetDistance)
        || animatesProperty(CSSPropertyOffsetPath)
        || animatesProperty(CSSPropertyOffsetPosition)
        || animatesProperty(CSSPropertyOffsetRotate);
}

bool KeyframeEffect::preventsAcceleration() const
{
#if ENABLE(THREADED_ANIMATIONS)
    if (canHaveAcceleratedRepresentation())
        return false;
#endif

    // We cannot run accelerated transform animations if a motion path is applied
    // to an element, either through the underlying style, or through a keyframe.
    if (auto target = targetStyleable()) {
        if (auto* lastStyleChangeEventStyle = target->lastStyleChangeEventStyle()) {
            if (!lastStyleChangeEventStyle->offsetPath().isNone())
                return true;
        }
    }

    if (animatesMotionPath())
        return true;

    if (m_acceleratedPropertiesState == AcceleratedProperties::None)
        return false;

    return !canBeAccelerated() || m_runningAccelerated == RunningAccelerated::Failed;
}

void KeyframeEffect::updateAcceleratedActions()
{
#if ENABLE(THREADED_ANIMATIONS)
    if (canHaveAcceleratedRepresentation())
        return;
#endif

    auto target = targetStyleable();
    if (!target || !AnimationRenderServices::singleton().isComposited(*target))
        return;

    if (!canBeAccelerated())
        return;

    auto computedTiming = getComputedTiming();

    // If we're not already running accelerated, the only thing we're interested in is whether we need to start the animation
    // which we need to do once we're in the active phase. Otherwise, there's no change in accelerated state to consider.
    bool isActive = computedTiming.phase == AnimationEffectPhase::Active;
    if (m_runningAccelerated == RunningAccelerated::NotStarted) {
        if (isActive && protect(animation())->playState() == WebAnimation::PlayState::Running)
            addPendingAcceleratedAction(AcceleratedAction::Play);
        return;
    }

    // If we're no longer active, we need to remove the accelerated animation.
    if (!isActive) {
        addPendingAcceleratedAction(AcceleratedAction::Stop);
        return;
    }

    auto playState = protect(animation())->playState();
    // The only thing left to consider is whether we need to pause or resume the animation following a change of play-state.
    if (playState == WebAnimation::PlayState::Paused) {
        if (m_lastRecordedAcceleratedAction != AcceleratedAction::Pause) {
            if (m_lastRecordedAcceleratedAction == AcceleratedAction::Stop)
                addPendingAcceleratedAction(AcceleratedAction::Play);
            addPendingAcceleratedAction(AcceleratedAction::Pause);
        }
    } else if (playState == WebAnimation::PlayState::Running && isActive) {
        if (m_lastRecordedAcceleratedAction != AcceleratedAction::Play)
            addPendingAcceleratedAction(AcceleratedAction::Play);
    }
}

void KeyframeEffect::addPendingAcceleratedAction(AcceleratedAction action)
{
#if ENABLE(THREADED_ANIMATIONS)
    if (canHaveAcceleratedRepresentation())
        return;
#endif

    if (!animation())
        return;

    if (m_runningAccelerated == RunningAccelerated::Prevented || m_runningAccelerated == RunningAccelerated::Failed)
        return;

    if (action == m_lastRecordedAcceleratedAction)
        return;

    if (action == AcceleratedAction::Stop)
        m_pendingAcceleratedActions.clear();
    m_pendingAcceleratedActions.append(action);
    if (action != AcceleratedAction::UpdateProperties && action != AcceleratedAction::TransformChange)
        m_lastRecordedAcceleratedAction = action;
    protect(animation())->acceleratedStateDidChange();
}

void KeyframeEffect::animationDidTick()
{
    auto canSkipInvalidation = [this]() {
        if (!isCompletelyAccelerated() || !isRunningAccelerated())
            return false;
        if (getBasicTiming().phase != m_phaseAtLastApplication)
            return false;
#if ENABLE(THREADED_ANIMATIONS)
        if (canHaveAcceleratedRepresentation() && m_isAssociatedWithProgressBasedTimeline)
            return false;
#endif
        return true;
    };

    if (!canSkipInvalidation())
        invalidate();

    updateAcceleratedActions();

#if ENABLE(THREADED_ANIMATIONS)
    if (canHaveAcceleratedRepresentation() && isAboutToRunAccelerated()) {
        if (getBasicTiming().phase == AnimationEffectPhase::Active)
            updateAcceleratedAnimationIfNecessary();
    }
#endif

    if (RefPtr scrollTimeline = activeScrollTimeline())
        computeMissingKeyframeOffsets(m_parsedKeyframes, scrollTimeline.get(), protect(animation()));
}

void KeyframeEffect::animationBecameReady()
{
#if ENABLE(THREADED_ANIMATIONS)
    if (canHaveAcceleratedRepresentation())
        updateAcceleratedAnimationIfNecessary();
#endif
}

void KeyframeEffect::animationDidChangeTimingProperties()
{
    computeSomeKeyframesUseStepsOrLinearTimingFunctionWithPoints();
    updateAcceleratedAnimationIfNecessary();
    invalidate();
}

void KeyframeEffect::updateAcceleratedAnimationIfNecessary()
{
#if ENABLE(THREADED_ANIMATIONS)
    if (canHaveAcceleratedRepresentation()) {
        if (canBeAccelerated())
            scheduleAssociatedAcceleratedEffectStackUpdate();
        return;
    }
#endif

    if (isRunningAccelerated() || isAboutToRunAccelerated()) {
        if (canBeAccelerated())
            addPendingAcceleratedAction(AcceleratedAction::UpdateProperties);
        else {
            abilityToBeAcceleratedDidChange();
            addPendingAcceleratedAction(AcceleratedAction::Stop);
        }
    } else if (canBeAccelerated())
        m_runningAccelerated = RunningAccelerated::NotStarted;
}

void KeyframeEffect::animationDidFinish()
{
#if ENABLE(THREADED_ANIMATIONS)
    if (canHaveAcceleratedRepresentation() && !m_isAssociatedWithProgressBasedTimeline)
        updateAcceleratedAnimationIfNecessary();
#endif

    // An accelerated transform animation runs on the compositor without triggering layout, so a transform that extends
    // its scroll container's scrollable overflow leaves the container over-scrolled once the animation settles. Recompute
    // overflow at completion so the scroll offset is re-clamped -- but only when the enclosing scroll container is actually
    // scrolled, since otherwise there is nothing to re-clamp and forcing layout would needlessly repaint every composited
    // transform animation on completion. webkit.org/b/318289.
    if (animatablePropertiesContainTransformRelatedProperty(animatedProperties())) {
        if (auto target = targetStyleable())
            AnimationRenderServices::singleton().transformAnimationDidFinish(*target);
    }
}

void KeyframeEffect::animationPlaybackRateDidChange()
{
    AnimationEffect::animationPlaybackRateDidChange();

    updateAcceleratedAnimationIfNecessary();
}

void KeyframeEffect::transformRelatedPropertyDidChange()
{
    ASSERT(isRunningAcceleratedTransformRelatedAnimation());
    auto hasTransformRelatedPropertyWithImplicitKeyframe = animatablePropertiesContainTransformRelatedProperty(m_acceleratedPropertiesWithImplicitKeyframe);
    addPendingAcceleratedAction(hasTransformRelatedPropertyWithImplicitKeyframe ? AcceleratedAction::UpdateProperties : AcceleratedAction::TransformChange);
}

std::optional<KeyframeEffect::RecomputationReason> KeyframeEffect::recomputeKeyframesIfNecessary(const Style::ComputedStyle* previousUnanimatedStyle, const Style::ComputedStyle& unanimatedStyle, const Style::ResolutionContext& resolutionContext)
{
    if (m_animationType == WebAnimationType::CSSTransition)
        return { };

    auto fontSizeChanged = [&]() {
        return previousUnanimatedStyle && previousUnanimatedStyle->computedFontSize() != unanimatedStyle.computedFontSize();
    };

    auto fontWeightChanged = [&]() {
        return m_blendingKeyframes.usesRelativeFontWeight() && previousUnanimatedStyle
        && previousUnanimatedStyle->fontWeight() != unanimatedStyle.fontWeight();
    };

    auto cssVariableChanged = [&]() {
        if (previousUnanimatedStyle && m_blendingKeyframes.hasSubstitutionFunctions()) {
            if (!previousUnanimatedStyle->customPropertiesEqual(unanimatedStyle))
                return true;
        }
        return false;
    };

    auto hasPropertyExplicitlySetToInherit = [&]() {
        return !m_blendingKeyframes.propertiesSetToInherit().isEmpty();
    };

    auto propertySetToCurrentColorChanged = [&]() {
        // If the "color" property itself is set to "currentcolor" on a keyframe, we always recompute keyframes.
        if (m_blendingKeyframes.hasColorSetToCurrentColor())
            return true;
        // For all other color-related properties set to "currentcolor" on a keyframe, it's sufficient to check
        // whether the value "color" resolves to has changed since the last style resolution.
        return m_blendingKeyframes.hasPropertySetToCurrentColor() && previousUnanimatedStyle
        && previousUnanimatedStyle->color() != unanimatedStyle.color();
    };

    auto logicalPropertyChanged = [&]() {
        if (!previousUnanimatedStyle)
            return false;

        if (previousUnanimatedStyle->writingMode() == unanimatedStyle.writingMode())
            return false;

        if (!m_blendingKeyframes.isEmpty())
            return m_blendingKeyframes.containsDirectionAwareProperty();

        for (auto& keyframe : m_parsedKeyframes) {
            for (auto property : keyframe.styleStrings.keys()) {
                if (CSSProperty::isDirectionAwareProperty(property))
                    return true;
            }
        }

        return false;
    }();

    auto usesAnchorFunctions = m_blendingKeyframes.usesAnchorFunctions();
    auto usesTreeCountingFunctions = m_blendingKeyframes.usesTreeCountingFunctions();
    auto hasPropertiesWithRevert = m_blendingKeyframes.hasPropertiesWithRevertRuleOrLayer();

    if (logicalPropertyChanged || fontSizeChanged() || fontWeightChanged() || cssVariableChanged() || hasPropertyExplicitlySetToInherit() || propertySetToCurrentColorChanged() || usesAnchorFunctions || usesTreeCountingFunctions || hasPropertiesWithRevert) {
        switch (m_animationType) {
        case WebAnimationType::CSSTransition:
            ASSERT_NOT_REACHED();
            break;
        case WebAnimationType::CSSAnimation:
            computeCSSAnimationBlendingKeyframes(unanimatedStyle, resolutionContext);
            break;
        case WebAnimationType::WebAnimation:
            clearBlendingKeyframes();
            break;
        }

        return logicalPropertyChanged ? KeyframeEffect::RecomputationReason::LogicalPropertyChange : KeyframeEffect::RecomputationReason::Other;
    }

    return { };
}

void KeyframeEffect::animationWasCanceled()
{
#if ENABLE(THREADED_ANIMATIONS)
    if (canHaveAcceleratedRepresentation()) {
        updateAcceleratedAnimationIfNecessary();
        return;
    }
#endif

    if (isRunningAccelerated() || isAboutToRunAccelerated())
        addPendingAcceleratedAction(AcceleratedAction::Stop);
}

void KeyframeEffect::wasAddedToEffectStack()
{
    m_inTargetEffectStack = true;
    invalidate();
}

void KeyframeEffect::wasRemovedFromEffectStack()
{
    m_inTargetEffectStack = false;

    if (!canBeAccelerated())
        return;

#if ENABLE(THREADED_ANIMATIONS)
    if (canHaveAcceleratedRepresentation())
        return;
#endif

    // If the effect was running accelerated, we need to mark it for removal straight away
    // since it will not be invalidated by a future call to KeyframeEffectStack::applyPendingAcceleratedActions().
    ASSERT(animation());
    if (isRunningAccelerated() || isAboutToRunAccelerated()) {
        Ref animation = *this->animation();
        bool isFinishingNaturally = animation->hasPendingFinishNotification() || animation->playState() == WebAnimation::PlayState::Finished;

        m_pendingAcceleratedActions.clear();
        m_pendingAcceleratedActions.append(AcceleratedAction::Stop);

        if (isFinishingNaturally) {
            // Don't immediately stop animations that are finishing naturally - delay cleanup via microtask
            // to allow the finished promise callback to observe the final animation state (e.g., layer tree).
            // Only immediately stop animations removed mid-flight.
            if (RefPtr context = animation->scriptExecutionContext()) {
                context->eventLoop().queueMicrotask([protectedThis = Ref { *this }] {
                    protectedThis->applyPendingAcceleratedActions();
                });
            }
        } else
            applyPendingAcceleratedActions();
    }
}

void KeyframeEffect::willChangeRenderer()
{
#if ENABLE(THREADED_ANIMATIONS)
    if (canHaveAcceleratedRepresentation()) {
        updateAcceleratedAnimationIfNecessary();
        return;
    }
#endif

    if (isRunningAccelerated() || isAboutToRunAccelerated())
        addPendingAcceleratedAction(AcceleratedAction::Stop);
}

void KeyframeEffect::animationSuspensionStateDidChange(bool animationIsSuspended)
{
#if ENABLE(THREADED_ANIMATIONS)
    if (canHaveAcceleratedRepresentation()) {
        // Ensure we mark the target as dirty since suspension will affect the accelerated state
        // and, as a result, the computed style, which may not have accounted for accelerated
        // effects previously, may now need to.
        invalidate();

        scheduleAssociatedAcceleratedEffectStackUpdate();
        return;
    }
#endif

    if (isRunningAccelerated() || isAboutToRunAccelerated())
        addPendingAcceleratedAction(animationIsSuspended ? AcceleratedAction::Pause : AcceleratedAction::Play);
}

void KeyframeEffect::applyPendingAcceleratedActionsOrUpdateTimingProperties()
{
#if ENABLE(THREADED_ANIMATIONS)
    if (canHaveAcceleratedRepresentation())
        return;
#endif

    if (m_pendingAcceleratedActions.isEmpty()) {
        if (!canBeAccelerated() || getComputedTiming().phase != AnimationEffectPhase::Active)
            return;
        m_pendingAcceleratedActions.append(AcceleratedAction::UpdateProperties);
        m_lastRecordedAcceleratedAction = AcceleratedAction::Play;
        applyPendingAcceleratedActions();
        m_pendingAcceleratedActions.clear();
    } else
        applyPendingAcceleratedActions();
}

void KeyframeEffect::applyPendingAcceleratedActions()
{
#if ENABLE(THREADED_ANIMATIONS)
    if (canHaveAcceleratedRepresentation())
        return;
#endif

    CanBeAcceleratedMutationScope mutationScope(this);

    // Once an accelerated animation has been committed, we no longer want to force a layout.
    // This should have been performed by a call to forceLayoutIfNeeded() prior to applying
    // pending accelerated actions.
    m_needsForcedLayout = false;

    if (m_pendingAcceleratedActions.isEmpty())
        return;

    if (!animation())
        return;

    auto& renderServices = AnimationRenderServices::singleton();
    auto target = targetStyleable();
    if (!target || !renderServices.isComposited(*target)) {
        // The renderer may no longer be composited because the accelerated animation ended before we had a chance to update it,
        // in which case if we asked for the animation to stop, we can discard the current set of accelerated actions.
        if (m_lastRecordedAcceleratedAction == AcceleratedAction::Stop) {
            m_pendingAcceleratedActions.clear();
            m_runningAccelerated = RunningAccelerated::NotStarted;
        }
        return;
    }

    auto pendingAcceleratedActions = m_pendingAcceleratedActions;
    m_pendingAcceleratedActions.clear();

    auto timeOffset = [&] {
        // To simplify the code we use a default of 0s for an unresolved current time since for a Stop action that is acceptable.
        auto cssNumberishTimeOffset = protect(animation())->currentTime().value_or(0_s) - delay();
        ASSERT(cssNumberishTimeOffset.time());
        return cssNumberishTimeOffset.time()->seconds();
    };

    auto startAnimation = [&]() -> RunningAccelerated {
        if (isRunningAccelerated())
            renderServices.endAcceleratedAnimation(*target, m_blendingKeyframes);

        ASSERT(m_target);
        auto* effectStack = m_target->keyframeEffectStack(m_pseudoElementIdentifier);
        ASSERT(effectStack);

        if ((m_blendingKeyframes.hasWidthDependentTransform() && effectStack->containsProperty(CSSPropertyWidth))
            || (m_blendingKeyframes.hasHeightDependentTransform() && effectStack->containsProperty(CSSPropertyHeight)))
            return RunningAccelerated::Prevented;

        if (!effectStack->allowsAcceleration())
            return RunningAccelerated::Prevented;

        if (!m_hasImplicitKeyframeForAcceleratedProperty)
            return renderServices.startAcceleratedAnimation(*target, timeOffset(), *this, m_blendingKeyframes) ? RunningAccelerated::Yes : RunningAccelerated::Failed;

        // We need to resolve all animations up to this point to ensure any forward-filling
        // effect is accounted for when computing the "from" value for the accelerated animation.
        auto underlyingStyle = [&]() {
            if (CheckedPtr lastStyleChangeEventStyle = m_target->lastStyleChangeEventStyle(m_pseudoElementIdentifier))
                return Style::ComputedStyle::clonePtr(*lastStyleChangeEventStyle);
            return Style::ComputedStyle::clonePtr(currentStyle());
        }();

        for (const auto& effect : effectStack->sortedEffects()) {
            if (this == effect.get())
                break;
            auto computedTiming = effect->getComputedTiming();
            if (computedTiming.progress)
                effect->setAnimatedPropertiesInStyle(*underlyingStyle, computedTiming);
        }

        BlendingKeyframes explicitKeyframes(m_blendingKeyframes.identifier());
        explicitKeyframes.copyKeyframes(m_blendingKeyframes);
        explicitKeyframes.fillImplicitKeyframes(*this, *underlyingStyle);
        return renderServices.startAcceleratedAnimation(*target, timeOffset(), *this, explicitKeyframes) ? RunningAccelerated::Yes : RunningAccelerated::Failed;
    };

    for (const auto& action : pendingAcceleratedActions) {
        switch (action) {
        case AcceleratedAction::Play:
            m_runningAccelerated = startAnimation();
            LOG_WITH_STREAM(Animations, stream << "KeyframeEffect " << this << " applyPendingAcceleratedActions " << m_blendingKeyframes.acceleratedAnimationName() << " Play, started accelerated: " << isRunningAccelerated());
            if (!isRunningAccelerated()) {
                m_lastRecordedAcceleratedAction = AcceleratedAction::Stop;
                return;
            }
            break;
        case AcceleratedAction::Pause:
            renderServices.pauseAcceleratedAnimation(*target, timeOffset(), m_blendingKeyframes);
            break;
        case AcceleratedAction::UpdateProperties:
            m_runningAccelerated = startAnimation();
            LOG_WITH_STREAM(Animations, stream << "KeyframeEffect " << this << " applyPendingAcceleratedActions " << m_blendingKeyframes.acceleratedAnimationName() << " UpdateProperties, started accelerated: " << isRunningAccelerated());
            if (protect(animation())->playState() == WebAnimation::PlayState::Paused)
                renderServices.pauseAcceleratedAnimation(*target, timeOffset(), m_blendingKeyframes);
            break;
        case AcceleratedAction::Stop:
            ASSERT(document());
            renderServices.endAcceleratedAnimation(*target, m_blendingKeyframes);
            if (!document()->renderTreeBeingDestroyed())
                protect(m_target)->invalidateStyleAndLayerComposition();
            m_runningAccelerated = canBeAccelerated() ? RunningAccelerated::NotStarted : RunningAccelerated::Prevented;
            break;
        case AcceleratedAction::TransformChange:
            renderServices.transformRelatedPropertyDidChange(*target);
            break;
        }
    }
}

Document* KeyframeEffect::document() const
{
    if (m_document)
        return m_document.get();
    return m_target ? &m_target->document() : nullptr;
}

// G4 D8: the reference box Interpolation::Client consumers (transform blending) read, as the border box of the target's
// renderer; no box is the empty size.
std::optional<LayoutSize> KeyframeEffect::referenceBoxSize() const
{
    auto target = targetStyleable();
    if (!target)
        return std::nullopt;

    m_referenceBoxSizeOfLastBlend = AnimationRenderServices::singleton().borderBoxSize(*target);
    DocumentAnimationExtension::effectDependsOnReferenceBox(protect(target->element.document()), const_cast<KeyframeEffect&>(*this));
    return m_referenceBoxSizeOfLastBlend;
}

bool KeyframeEffect::referenceBoxSizeDidChange() const
{
    auto target = targetStyleable();
    return target && AnimationRenderServices::singleton().borderBoxSize(*target) != m_referenceBoxSizeOfLastBlend;
}

const Style::ComputedStyle& KeyframeEffect::currentStyle() const
{
    if (auto target = targetStyleable()) {
        if (auto* boxStyle = AnimationRenderServices::singleton().boxStyle(*target))
            return *boxStyle;
        // Without the style composer, and in a program made from the crates, where nothing looks at boxes for animations, the style
        // of the target is its computed style, when it has been resolved.
        if (Ref document = target->element.document(); isRendererFree(document) || !document->windowServices()) {
            if (auto* style = target->element.existingComputedStyle()) {
                if (!target->pseudoElementIdentifier)
                    return *style;
                if (auto* pseudoElementStyle = style->pseudoElementStyle(*target->pseudoElementIdentifier))
                    return *pseudoElementStyle;
            }
        }
    }
    return Style::ComputedStyle::defaultStyleSingleton();
}

bool KeyframeEffect::computeExtentOfTransformAnimation(LayoutRect& bounds) const
{
    ASSERT(animatablePropertiesContainTransformRelatedProperty(m_blendingKeyframes.properties()));

    auto target = targetStyleable();
    auto& renderServices = AnimationRenderServices::singleton();
    auto transformOperationData = target ? renderServices.transformOperationData(*target) : std::nullopt;
    if (!transformOperationData)
        return true; // Non-boxes don't get transformed;

    // FIXME: add extent computation for animated CSS Motion Path properties.
    if (animatesMotionPath())
        return true;

    LayoutRect cumulativeBounds;

    CheckedPtr unanimatedStyle = [&]() {
        if (auto* lastStyleChangeEventStyle = target->lastStyleChangeEventStyle())
            return lastStyleChangeEventStyle;
        return renderServices.boxStyle(*target);
    }();
    if (!unanimatedStyle)
        return true;

    auto addStyleToCumulativeBounds = [&](const Style::ComputedStyle& style) {
        auto keyframeBounds = bounds;

        auto transform = Style::TransformResolver::computeTransform(style, *transformOperationData);
        if (!transform.isAffine())
            return false;

        TransformationMatrix::Decomposed2Type fromDecomp;
        if (!transform.decompose2(fromDecomp))
            return false;

        auto hasRotation = [&] {
            if (fromDecomp.angle || style.rotate().affectedByTransformOrigin())
                return true;
            for (auto& operation : style.transform()) {
                if (operation->type() == Style::TransformFunctionType::Rotate)
                    return true;
            }
            return false;
        }();

        // FIXME: it may be better to find a way to replace all rotation angles
        // in transforms with a 90deg angle.
        if (hasRotation)
            keyframeBounds = LayoutRect(boundsOfRotatingRect(keyframeBounds));

        cumulativeBounds.unite(transform.mapRect(keyframeBounds));
        return true;
    };

    bool computedBoundsForFromKeyframe = false;
    bool computedBoundsForToKeyframe = false;
    for (const auto& keyframe : m_blendingKeyframes) {
        if (!animatablePropertiesContainTransformRelatedProperty(keyframe.properties()))
            continue;

        auto offset = keyframe.offset();
        if (std::isnan(offset))
            return false;

        if (!offset)
            computedBoundsForFromKeyframe = true;
        if (offset == 1.0)
            computedBoundsForToKeyframe = true;

        auto blendedStyleForKeyframe = Style::ComputedStyle::clonePtr(*unanimatedStyle);

        ComputedEffectTiming computedTiming;
        computedTiming.currentIteration = 0;
        computedTiming.progress = offset;

        setAnimatedPropertiesInStyle(*blendedStyleForKeyframe, computedTiming);

        if (!addStyleToCumulativeBounds(*blendedStyleForKeyframe))
            return false;
    }

    if (!computedBoundsForFromKeyframe || !computedBoundsForToKeyframe) {
        if (!addStyleToCumulativeBounds(*unanimatedStyle))
            return false;
    }

    bounds = cumulativeBounds;
    return true;
}

bool KeyframeEffect::requiresPseudoElement() const
{
    return m_animationType == WebAnimationType::WebAnimation && targetsPseudoElement();
}

std::optional<double> KeyframeEffect::progressUntilNextStep(double iterationProgress) const
{
    ASSERT(iterationProgress >= 0 && iterationProgress <= 1);

    if (auto progress = AnimationEffect::progressUntilNextStep(iterationProgress))
        return progress;

    if (!is<LinearTimingFunction>(timingFunction()) || !m_someKeyframesUseStepsTimingFunction)
        return std::nullopt;

    if (m_blendingKeyframes.isEmpty())
        return std::nullopt;

    auto progressUntilNextStepInInterval = [iterationProgress](double intervalStartProgress, double intervalEndProgress, const TimingFunction* timingFunction) -> std::optional<double> {
        auto* stepsTimingFunction = dynamicDowncast<StepsTimingFunction>(timingFunction);
        if (!stepsTimingFunction)
            return std::nullopt;

        auto numberOfSteps = stepsTimingFunction->numberOfSteps();
        auto intervalProgress = intervalEndProgress - intervalStartProgress;
        auto iterationProgressMappedToCurrentInterval = (iterationProgress - intervalStartProgress) / intervalProgress;
        auto nextStepProgress = ceil(iterationProgressMappedToCurrentInterval * numberOfSteps) / numberOfSteps;
        return (nextStepProgress - iterationProgressMappedToCurrentInterval) * intervalProgress;
    };

    for (size_t i = 0; i < m_blendingKeyframes.size(); ++i) {
        auto intervalEndProgress = m_blendingKeyframes[i].offset();
        // We can stop once we find a keyframe for which the progress is more than the provided iteration progress.
        if (intervalEndProgress <= iterationProgress)
            continue;

        // In case we're on the first keyframe, then this means we are dealing with an implicit 0% keyframe.
        // This will be a linear timing function unless we're dealing with a CSS Animation which might have
        // the default timing function for its keyframes defined on its backing Animation object.
        if (!i) {
            if (RefPtr cssAnimation = dynamicDowncast<CSSAnimation>(animation()))
                return progressUntilNextStepInInterval(0, intervalEndProgress, cssAnimation->backingStyleAnimation().timingFunction().value.ptr());
            return std::nullopt;
        }

        return progressUntilNextStepInInterval(m_blendingKeyframes[i - 1].offset(), intervalEndProgress, protect(timingFunctionForKeyframeAtIndex(i - 1)));
    }

    // If we end up here, then this means we are dealing with an implicit 100% keyframe.
    // This will be a linear timing function unless we're dealing with a CSS Animation which might have
    // the default timing function for its keyframes defined on its backing Animation object.
    auto& lastExplicitKeyframe = m_blendingKeyframes[m_blendingKeyframes.size() - 1];
    if (RefPtr cssAnimation = dynamicDowncast<CSSAnimation>(animation()))
        return progressUntilNextStepInInterval(lastExplicitKeyframe.offset(), 1, cssAnimation->backingStyleAnimation().timingFunction().value.ptr());

    // In any other case, we are not dealing with an interval with a steps() timing function.
    return std::nullopt;
}

bool KeyframeEffect::ticksContinuouslyWhileActive() const
{
    auto doesNotAffectStyles = m_blendingKeyframes.isEmpty() || m_blendingKeyframes.properties().isEmpty();
    if (doesNotAffectStyles)
        return false;

    auto targetHasDisplayContents = [&]() {
        return m_target && !m_pseudoElementIdentifier && m_target->hasDisplayContents();
    };
    auto targetHasBox = [&]() {
        auto target = targetStyleable();
        return target && AnimationRenderServices::singleton().hasBox(*target);
    };
    if (!targetHasBox() && !m_blendingKeyframes.properties().contains(CSSPropertyDisplay) && !targetHasDisplayContents())
        return false;

    if (isCompletelyAccelerated() && isRunningAccelerated()) {
#if ENABLE(THREADED_ANIMATIONS)
        if (canHaveAcceleratedRepresentation())
            return !m_acceleratedRepresentation || !m_acceleratedRepresentation->disallowedProperties().isEmpty();
#endif
        return false;
    }

    return true;
}

Seconds KeyframeEffect::timeToNextTick(const BasicEffectTiming& timing)
{
    // CSS Animations need to trigger "animationiteration" events even if there is no need to
    // update styles while animating, so if we're dealing with one we must wait until the next iteration.
    // We only do this in case any CSS Animation event was registered since, in the general case, there's
    // a good chance that no such event listeners were registered and we can avoid some unnecessary
    // animation resolution scheduling.
    ASSERT(document());
    if (timing.phase == AnimationEffectPhase::Active && is<CSSAnimation>(animation())
        && document()->hasListenerType(Document::ListenerType::CSSAnimation)
        && !ticksContinuouslyWhileActive()) {
        if (auto iterationProgress = getComputedTiming().simpleIterationProgress)
            return iterationDuration() * (1 - *iterationProgress);
    }

    return AnimationEffect::timeToNextTick(timing);
}

void KeyframeEffect::setIterationComposite(IterationCompositeOperation iterationCompositeOperation)
{
    if (m_iterationCompositeOperation == iterationCompositeOperation)
        return;

    m_iterationCompositeOperation = iterationCompositeOperation;
    invalidate();
}

void KeyframeEffect::setComposite(CompositeOperation compositeOperation)
{
    if (m_compositeOperation == compositeOperation)
        return;

    CanBeAcceleratedMutationScope mutationScope(this);
    m_compositeOperation = compositeOperation;
    invalidate();

#if ENABLE(THREADED_ANIMATIONS)
    if (canHaveAcceleratedRepresentation())
        updateAcceleratedAnimationIfNecessary();
#endif
}

CompositeOperation KeyframeEffect::bindingsComposite() const
{
    if (RefPtr styleOriginatedAnimation = dynamicDowncast<StyleOriginatedAnimation>(animation()))
        styleOriginatedAnimation->flushPendingStyleChanges();
    return composite();
}

void KeyframeEffect::setBindingsComposite(CompositeOperation compositeOperation)
{
    setComposite(compositeOperation);
    if (auto* cssAnimation = dynamicDowncast<CSSAnimation>(animation()))
        cssAnimation->effectCompositeOperationWasSetUsingBindings();
}

void KeyframeEffect::computeHasImplicitKeyframeForAcceleratedProperty()
{
    m_hasImplicitKeyframeForAcceleratedProperty = [&]() {
        if (m_acceleratedPropertiesState == AcceleratedProperties::None)
            return false;

        ASSERT(document());
        auto& settings = document()->settings();

        if (!m_blendingKeyframes.isEmpty()) {
            // We make a list of all animated properties and consider them all
            // implicit until proven otherwise as we iterate through all keyframes.
            auto implicitZeroProperties = m_blendingKeyframes.properties();
            auto implicitOneProperties = m_blendingKeyframes.properties();
            for (auto& keyframe : m_blendingKeyframes) {
                // If the keyframe is for 0% or 100%, let's remove all of its properties from
                // our list of implicit properties.
                if (!implicitZeroProperties.isEmpty() && !keyframe.offset()) {
                    for (auto property : keyframe.properties())
                        implicitZeroProperties.remove(property);
                }
                if (!implicitOneProperties.isEmpty() && keyframe.offset() == 1) {
                    for (auto property : keyframe.properties())
                        implicitOneProperties.remove(property);
                }
            }
            // The only properties left are known to be implicit properties, so we must
            // check them for any accelerated property.
            for (auto implicitProperty : implicitZeroProperties) {
                if (Style::Interpolation::isAccelerated(implicitProperty, settings))
                    return true;
            }
            for (auto implicitProperty : implicitOneProperties) {
                if (Style::Interpolation::isAccelerated(implicitProperty, settings))
                    return true;
            }
            return false;
        }

        // We may not have computed keyframes yet, so we should check our parsed keyframes in the
        // same way we checked computed keyframes.
        for (auto& keyframe : m_parsedKeyframes) {
            // We keep three property lists, one which contains all properties seen across keyframes
            // which will be filtered eventually to only contain implicit properties, one containing
            // properties seen on the 0% keyframe and one containing properties seen on the 100% keyframe.
            HashSet<CSSPropertyID> implicitProperties;
            HashSet<CSSPropertyID> explicitZeroProperties;
            HashSet<CSSPropertyID> explicitOneProperties;
            auto styleProperties = keyframe.style;
            for (auto propertyReference : styleProperties.get()) {
                auto computedOffset = keyframe.computedOffset;
                if (std::isnan(computedOffset))
                    continue;
                auto property = propertyReference.id();
                // All properties may end up being implicit.
                implicitProperties.add(property);
                if (!computedOffset)
                    explicitZeroProperties.add(property);
                else if (computedOffset == 1)
                    explicitOneProperties.add(property);
            }
            // Let's remove all properties found on the 0% and 100% keyframes from the list of potential implicit properties.
            for (auto explicitProperty : explicitZeroProperties)
                implicitProperties.remove(explicitProperty);
            for (auto explicitProperty : explicitOneProperties)
                implicitProperties.remove(explicitProperty);
            // At this point all properties left in implicitProperties are known to be implicit,
            // so we must check them for any accelerated property.
            for (auto implicitProperty : implicitProperties) {
                if (Style::Interpolation::isAccelerated(implicitProperty, settings))
                    return true;
            }
        }
        return false;
    }();
}

void KeyframeEffect::computeHasKeyframeComposingAcceleratedProperty()
{
    m_hasKeyframeComposingAcceleratedProperty = [&]() {
        if (m_acceleratedPropertiesState == AcceleratedProperties::None)
            return false;

        ASSERT(document());
        auto& settings = document()->settings();

        if (!m_blendingKeyframes.isEmpty()) {
            for (auto& keyframe : m_blendingKeyframes) {
                // If we find a keyframe with a composite operation, we check whether one
                // of its properties is accelerated.
                if (auto keyframeComposite = keyframe.compositeOperation()) {
                    if (*keyframeComposite != CompositeOperation::Replace) {
                        for (auto property : keyframe.properties()) {
                            if (Style::Interpolation::isAccelerated(property, settings))
                                return true;
                        }
                    }
                }
            }
            return false;
        }

        // We may not have computed keyframes yet, so we should check our parsed keyframes in the
        // same way we checked computed keyframes.
        for (auto& keyframe : m_parsedKeyframes) {
            if (keyframe.composite != CompositeOperationOrAuto::Add && keyframe.composite != CompositeOperationOrAuto::Accumulate)
                continue;
            auto styleProperties = keyframe.style;
            for (auto property : styleProperties.get()) {
                if (Style::Interpolation::isAccelerated(property.id(), settings))
                    return true;
            }
        }
        return false;
    }();
}

void KeyframeEffect::computeHasAcceleratedPropertyOverriddenByCascadeProperty()
{
    if (!m_inTargetEffectStack)
        return;

    ASSERT(m_target);
    auto* effectStack = m_target->keyframeEffectStack(m_pseudoElementIdentifier);
    if (!effectStack)
        return;

    auto relevantAcceleratedPropertiesOverriddenByCascade = effectStack->acceleratedPropertiesOverriddenByCascade().intersectionWith(animatedProperties());
    m_hasAcceleratedPropertyOverriddenByCascadeProperty = !relevantAcceleratedPropertiesOverriddenByCascade.isEmpty();
}

void KeyframeEffect::computeHasReferenceFilter()
{
    m_hasReferenceFilter = [&]() {
        if (m_blendingKeyframes.isEmpty())
            return false;

        auto animatesFilterProperty = [&]() {
            if (m_blendingKeyframes.containsProperty(CSSPropertyFilter))
                return true;
            if (m_blendingKeyframes.containsProperty(CSSPropertyWebkitBackdropFilter) || m_blendingKeyframes.containsProperty(CSSPropertyBackdropFilter))
                return true;
            return false;
        }();

        if (!animatesFilterProperty)
            return false;

        auto styleContainsFilter = [](const Style::ComputedStyle& style) {
            if (style.filter().hasReferenceFilter())
                return true;
            if (style.backdropFilter().hasReferenceFilter())
                return true;
            return false;
        };

        if (auto target = targetStyleable()) {
            if (CheckedPtr style = target->lastStyleChangeEventStyle()) {
                if (m_blendingKeyframes.hasImplicitKeyframes() && styleContainsFilter(*style))
                    return true;
            }
        }

        for (auto& keyframe : m_blendingKeyframes) {
            if (CheckedPtr style = keyframe.style()) {
                if (styleContainsFilter(*style))
                    return true;
            }
        }

        return false;
    }();
}

void KeyframeEffect::computeAnimationIsAcceleratedAndAffectsAnchorGeometry()
{
    m_animationIsAcceleratedAndAffectsAnchorGeometry = [&]() {
        bool animationIsAcceleratedAndAffectsGeometry = [&] () {
            if (m_blendingKeyframes.isEmpty())
                return false;

            if (m_acceleratedPropertiesState == AcceleratedProperties::None)
                return false;

            RefPtr protectedDocument = document();
            if (!protectedDocument)
                return false;

            HashSet<CSSPropertyID> geometryAffectingAcceleratedProperty { CSSProperty::allAcceleratedAnimationProperties(protectedDocument->settings()) };
            // Allow properties we know don't affect geometry.
            geometryAffectingAcceleratedProperty.remove(CSSPropertyOpacity);
            geometryAffectingAcceleratedProperty.remove(CSSPropertyFilter);
            geometryAffectingAcceleratedProperty.remove(CSSPropertyBackdropFilter);

            for (auto property : geometryAffectingAcceleratedProperty) {
                if (m_blendingKeyframes.properties().contains(property))
                    return true;
            }

            return false;
        }();

        if (!animationIsAcceleratedAndAffectsGeometry)
            return false;

        bool targetIsAncestorContainerOfAnchors = [target = targetStyleable()] () {
            if (!target)
                return false;

            return AnimationRenderServices::singleton().isAncestorContainerOfAnchors(*target);
        }();

        return targetIsAncestorContainerOfAnchors;
    }();
}

void KeyframeEffect::computeHasSizeDependentTransform()
{
    m_animatesSizeAndSizeDependentTransform = (m_blendingKeyframes.hasWidthDependentTransform() && m_blendingKeyframes.containsProperty(CSSPropertyWidth))
        || (m_blendingKeyframes.hasHeightDependentTransform() && m_blendingKeyframes.containsProperty(CSSPropertyHeight));

    // If this is a ::view-transition-group pseudo element with the UA-generated transform
    // and width/height animations, then prevent the transform component from being applied
    // asynchronously to ensure they remain synchronized. Since the transform usually animates
    // the position at the same time as the size animates, even slight desynchronizations look
    // stuttery.
    if (auto target = targetStyleable()) {
        if (target->pseudoElementIdentifier && target->pseudoElementIdentifier->type == PseudoElementType::ViewTransitionGroup)
            m_animatesSizeAndSizeDependentTransform |= ((m_blendingKeyframes.containsProperty(CSSPropertyWidth) || m_blendingKeyframes.containsProperty(CSSPropertyHeight)) && m_blendingKeyframes.containsProperty(CSSPropertyTransform));
    }
}

void KeyframeEffect::effectStackNoLongerPreventsAcceleration()
{
    if (m_runningAccelerated == RunningAccelerated::Failed)
        return;

    if (m_runningAccelerated == RunningAccelerated::Prevented)
        m_runningAccelerated = RunningAccelerated::NotStarted;

    updateAcceleratedActions();
}

void KeyframeEffect::effectStackNoLongerAllowsAcceleration()
{
    addPendingAcceleratedAction(AcceleratedAction::Stop);
}

void KeyframeEffect::effectStackNoLongerAllowsAccelerationDuringAcceleratedActionApplication()
{
#if ENABLE(THREADED_ANIMATIONS)
    if (canHaveAcceleratedRepresentation()) {
        ASSERT([&] {
            if (RefPtr document = this->document()) {
                Ref settings = document->settings();
                if (settings->threadedScrollDrivenAnimationsEnabled() && settings->threadedTimeBasedAnimationsEnabled())
                    return false;
            }
            return true;
        }());
        scheduleAssociatedAcceleratedEffectStackUpdate();
        return;
    }
#endif

    m_pendingAcceleratedActions.append(AcceleratedAction::Stop);
    m_lastRecordedAcceleratedAction = AcceleratedAction::Stop;
    applyPendingAcceleratedActions();
    m_pendingAcceleratedActions.clear();
}

void KeyframeEffect::abilityToBeAcceleratedDidChange()
{
#if ENABLE(THREADED_ANIMATIONS)
    if (canHaveAcceleratedRepresentation()) {
        scheduleAssociatedAcceleratedEffectStackUpdate();
        return;
    }
#endif

    if (!m_inTargetEffectStack)
        return;

    ASSERT(m_target);
    if (auto* effectStack = m_target->keyframeEffectStack(m_pseudoElementIdentifier))
        effectStack->effectAbilityToBeAcceleratedDidChange(*this);
}

void KeyframeEffect::acceleratedPropertiesOverriddenByCascadeDidChange()
{
    CanBeAcceleratedMutationScope mutationScope(this);
    computeHasAcceleratedPropertyOverriddenByCascadeProperty();
}

KeyframeEffect::CanBeAcceleratedMutationScope::CanBeAcceleratedMutationScope(KeyframeEffect* effect)
    : m_effect(effect)
{
    ASSERT(effect);
    m_couldOriginallyPreventAcceleration = effect->preventsAcceleration();
#if ENABLE(THREADED_ANIMATIONS)
    m_couldOriginallyBeAccelerated = effect->canBeAccelerated();
#endif
}

KeyframeEffect::CanBeAcceleratedMutationScope::~CanBeAcceleratedMutationScope()
{
    if (!m_effect)
        return;

    Ref effect = *m_effect;
    if (m_couldOriginallyPreventAcceleration != effect->preventsAcceleration())
        effect->abilityToBeAcceleratedDidChange();
#if ENABLE(THREADED_ANIMATIONS)
    else if (m_couldOriginallyBeAccelerated != effect->canBeAccelerated())
        effect->abilityToBeAcceleratedDidChange();
#endif
}

#if ENABLE(THREADED_ANIMATIONS)
static bool acceleratedPropertyDidChange(AnimatableCSSProperty property, const Style::ComputedStyle& previousStyle, const Style::ComputedStyle& currentStyle, const Settings& settings)
{
#if ASSERT_ENABLED
    ASSERT(Style::Interpolation::isAccelerated(property, settings));
#else
    UNUSED_PARAM(settings);
#endif
    ASSERT(std::holds_alternative<CSSPropertyID>(property));

    switch (std::get<CSSPropertyID>(property)) {
    case CSSPropertyOpacity:
        return previousStyle.opacity() != currentStyle.opacity();
    case CSSPropertyTransform:
        return previousStyle.transform() != currentStyle.transform();
    case CSSPropertyTranslate:
        return previousStyle.translate() != currentStyle.translate();
    case CSSPropertyScale:
        return previousStyle.scale() != currentStyle.scale();
    case CSSPropertyRotate:
        return previousStyle.rotate() != currentStyle.rotate();
    case CSSPropertyOffsetPath:
        return previousStyle.offsetPath() != currentStyle.offsetPath();
    case CSSPropertyOffsetDistance:
        return previousStyle.offsetDistance() != currentStyle.offsetDistance();
    case CSSPropertyOffsetPosition:
        return previousStyle.offsetPosition() != currentStyle.offsetPosition();
    case CSSPropertyOffsetAnchor:
        return previousStyle.offsetAnchor() != currentStyle.offsetAnchor();
    case CSSPropertyOffsetRotate:
        return previousStyle.offsetRotate() != currentStyle.offsetRotate();
    case CSSPropertyFilter:
        return previousStyle.filter() != currentStyle.filter();
    case CSSPropertyBackdropFilter:
    case CSSPropertyWebkitBackdropFilter:
        return previousStyle.backdropFilter() != currentStyle.backdropFilter();
    default:
        ASSERT_NOT_REACHED();
        break;
    }

    return false;
}
#endif

void KeyframeEffect::lastStyleChangeEventStyleDidChange(const Style::ComputedStyle* previousStyle, const Style::ComputedStyle* currentStyle)
{
#if ENABLE(THREADED_ANIMATIONS)
    auto wasRunningAccelerated = isRunningAccelerated();
#endif

    if (currentStyle)
        computeHasReferenceFilter();

#if ENABLE(THREADED_ANIMATIONS)
    if (canHaveAcceleratedRepresentation()) {
        if (!wasRunningAccelerated)
            return;

        if ((previousStyle && !currentStyle) || (!previousStyle && currentStyle)) {
            scheduleAssociatedAcceleratedEffectStackUpdate();
            return;
        }

        ASSERT(document());
        auto& settings = document()->settings();

        ASSERT(previousStyle && currentStyle);
        for (auto property : CSSProperty::allAcceleratedAnimationProperties(settings)) {
            if (acceleratedPropertyDidChange(property, *previousStyle, *currentStyle, settings)) {
                scheduleAssociatedAcceleratedEffectStackUpdate();
                return;
            }
        }

        return;
    }
#endif

    auto hasMotionPath = [](const Style::ComputedStyle* style) {
        return style && !style->offsetPath().isNone();
    };

    if (hasMotionPath(previousStyle) != hasMotionPath(currentStyle))
        abilityToBeAcceleratedDidChange();
}

bool KeyframeEffect::preventsAnimationReadiness() const
{
    // https://drafts.csswg.org/web-animations-1/#ready
    // An animation cannot be ready if it's associated with a document that does not have a browsing
    // context since this will prevent the first frame of the animmation from being rendered.
    // Without a window, the host that drives the document's time renders its frames: it counts as that browsing context.
    RefPtr document = this->document();
    if (!document || document->hasBrowsingContext())
        return false;
    CheckedPtr controller = DocumentAnimationExtension::timelinesController(*document);
    return !controller || !controller->isDrivenByHost();
}

#if ENABLE(THREADED_ANIMATIONS)
KeyframeEffect::StackMembershipMutationScope::StackMembershipMutationScope(KeyframeEffect& effect)
    : m_effect(&effect)
{
    if (effect.m_target) {
        m_originalTarget = effect.m_target;
        m_originalPseudoElementIdentifier = effect.m_pseudoElementIdentifier;
    }
}

KeyframeEffect::StackMembershipMutationScope::~StackMembershipMutationScope()
{
    auto originalTargetStyleable = [&]() -> const std::optional<const Styleable> {
        if (m_originalTarget)
            return Styleable(*m_originalTarget, m_originalPseudoElementIdentifier);
        return std::nullopt;
    }();

    RefPtr effect = m_effect;
    if (effect->isRunningAccelerated()) {
        if (originalTargetStyleable != effect->targetStyleable())
            effect->scheduleAssociatedAcceleratedEffectStackUpdate(originalTargetStyleable);
        effect->scheduleAssociatedAcceleratedEffectStackUpdate();
    }
}

bool KeyframeEffect::canHaveAcceleratedRepresentation() const
{
    if (RefPtr document = this->document()) {
        auto& settings = document->settings();
        if (m_isAssociatedWithProgressBasedTimeline && settings.threadedScrollDrivenAnimationsEnabled())
            return true;
        if (!m_isAssociatedWithProgressBasedTimeline && settings.threadedTimeBasedAnimationsEnabled())
            return !document->quirks().shouldDisableThreadedAnimationsQuirk();
    }

    return false;
}

void KeyframeEffect::scheduleAssociatedAcceleratedEffectStackUpdate(const std::optional<const Styleable>& previousTarget)
{
    if (!canHaveAcceleratedRepresentation())
        return;

    ASSERT(document());
    if (!document()->hasHost())
        return;

    CheckedPtr timelinesController = DocumentAnimationExtension::timelinesController(*document());
    // The timelines controller may not exist if the effect's document never had a
    // DocumentTimeline created, which can happen when elements move between documents.
    if (!timelinesController)
        return;
    if (previousTarget)
        timelinesController->scheduleAcceleratedEffectStackUpdateForTarget(*previousTarget);
    if (auto currentTarget = targetStyleable())
        timelinesController->scheduleAcceleratedEffectStackUpdateForTarget(*currentTarget);
}

void KeyframeEffect::timelineAccelerationAbilityDidChange()
{
    if (canBeAccelerated(AccountForTimelineAccelerationAbility::No))
        scheduleAssociatedAcceleratedEffectStackUpdate();
}

Ref<AcceleratedEffect> KeyframeEffect::acceleratedRepresentation(const IntRect& borderBoxRect, const AcceleratedEffectValues& baseValues, OptionSet<AcceleratedEffectProperty>& disallowedProperties)
{
    updateComputedKeyframeOffsetsIfNeeded();
    Ref acceleratedEffect = AcceleratedEffect::create(*this, borderBoxRect, baseValues, disallowedProperties);
    m_acceleratedRepresentation = acceleratedEffect.ptr();
    return acceleratedEffect;
}
#endif

const KeyframeInterpolation::Keyframe& KeyframeEffect::keyframeAtIndex(size_t index) const
{
    ASSERT(index < m_blendingKeyframes.size());
    return m_blendingKeyframes[index];
}

const TimingFunction* KeyframeEffect::timingFunctionForKeyframe(const KeyframeInterpolation::Keyframe& keyframe) const
{
    if (auto* blendingKeyframe = dynamicDowncast<BlendingKeyframe>(keyframe))
        return timingFunctionForBlendingKeyframe(*blendingKeyframe);

    ASSERT_NOT_REACHED();
    return nullptr;
}

bool KeyframeEffect::isPropertyAdditiveOrCumulative(KeyframeInterpolation::Property property) const
{
    return WTF::switchOn(property, [&](AnimatableCSSProperty& animatableCSSProperty) {
        return Style::Interpolation::isAdditiveOrCumulative(animatableCSSProperty);
    }, [] (auto&) {
        ASSERT_NOT_REACHED();
        return false;
    });
}

RefPtr<const ScrollTimeline> KeyframeEffect::activeScrollTimeline() const
{
    RefPtr animation = this->animation();
    if (!animation)
        return nullptr;

    RefPtr scrollTimeline = dynamicDowncast<ScrollTimeline>(animation->timeline());
    if (scrollTimeline && scrollTimeline->currentTime())
        return scrollTimeline;

    return nullptr;
}

void KeyframeEffect::animationProgressBasedTimelineSourceDidChangeMetrics(const ResolvableTimelineRange& animationAttachmentRange)
{
    AnimationEffect::animationProgressBasedTimelineSourceDidChangeMetrics(animationAttachmentRange);
    m_needsComputedKeyframeOffsetsUpdate = true;
}

void KeyframeEffect::updateComputedKeyframeOffsetsIfNeeded()
{
    if (!m_needsComputedKeyframeOffsetsUpdate)
        return;

    // FIXME: also call this when metrics of the view timeline changes.

    RefPtr animation = this->animation();
    if (!animation)
        return;

    RefPtr scrollTimeline = dynamicDowncast<ScrollTimeline>(animation->timeline());
    if (scrollTimeline && !scrollTimeline->currentTime())
        return;

    if (!m_parsedKeyframes.isEmpty()) {
        // Make a copy of m_parsedKeyframes to be processed by computeMissingKeyframeOffsets() to
        // guarantee we don't modify this member variable with a potential getKeyframes() re-entrancy.
        auto parsedKeyframes = m_parsedKeyframes;
        computeMissingKeyframeOffsets(parsedKeyframes, scrollTimeline.get(), animation.get());
        m_parsedKeyframes = WTF::move(parsedKeyframes);
    }

    m_blendingKeyframes.updatedComputedOffsets([&](auto& specifiedOffset) {
        return computedOffset(specifiedOffset.name, specifiedOffset.value, scrollTimeline.get(), animation.get());
    });

    m_needsComputedKeyframeOffsetsUpdate = false;
};

// The property a keyframe's name stands for: a CSS property name (margin-left), the web's attribute form of it
// (marginLeft, with cssFloat and cssOffset for the two names that clash with script words), or a custom property.
static std::optional<CSSPropertyID> keyframePropertyID(const String& name)
{
    if (name == "cssFloat"_s)
        return CSSPropertyFloat;
    if (name == "cssOffset"_s)
        return CSSPropertyOffset;
    if (name.isEmpty() || !name.containsOnlyASCII())
        return std::nullopt;
    // camelCase to kebab-case: every upper case letter is a new word (webkitMask is -webkit-mask, as the web does it).
    StringBuilder builder;
    for (auto character : StringView(name).codeUnits()) {
        if (isASCIIUpper(character)) {
            builder.append('-');
            builder.append(toASCIILower(character));
        } else
            builder.append(character);
    }
    auto kebab = builder.toString().utf8();
    auto id = findCSSProperty(kebab.data(), kebab.length());
    if (id == CSSPropertyInvalid || id == CSSPropertyCustom)
        return std::nullopt;
    return id;
}

// Whether an animation can change the property: for a shorthand, one of its longhands. The web leaves the others out of a
// keyframe (animation-delay, direction, will-change).
static bool isAnimatableInKeyframe(CSSPropertyID property)
{
    // Interpolation knows the physical properties. Which one a flow-relative property (margin-inline-start) stands for
    // depends on the writing mode of the target, but not whether it can be animated.
    auto canAnimate = [](CSSPropertyID longhand) {
        return Style::Interpolation::canInterpolate(CSSProperty::resolveDirectionAwareProperty(longhand, WritingMode { }));
    };
    auto shorthand = shorthandForProperty(property);
    if (!shorthand.length())
        return canAnimate(property);
    return std::ranges::any_of(shorthand, canAnimate);
}

// The offset of a keyframe that a host gave as text, or nothing if the text is no offset: a number ("0.5", "calc(0.5)"), or what
// stands before the braces of a keyframe in a @keyframes rule ("50%", "entry 25%").
static std::optional<KeyframeEffect::KeyframeOffset> keyframeOffsetFromText(const String& text, const CSSParserContext& context)
{
    CSSTokenizer tokenizer(text);
    auto range = tokenizer.tokenRange();
    range.consumeWhitespace();
    auto state = CSS::PropertyParserState { .context = context };
    if (auto number = CSSPropertyParserHelpers::MetaConsumer<CSS::Number<>>::consume(range, state)) {
        range.consumeWhitespace();
        if (!range.atEnd())
            return std::nullopt;
        return Style::toStyleNoConversionDataRequired(*number).value;
    }

    auto keys = CSSPropertyParserHelpers::parseKeyframeKeyList(text, context);
    if (keys.size() != 1)
        return std::nullopt;
    auto [rangeName, offset] = keys[0];
    double percentage = Style::toStyleNoConversionDataRequired(offset).value;
    if (rangeName == CSSValueNormal)
        return percentage / 100;
    return TimelineRangeOffset { nameString(rangeName), CSSNumericFactory::percent(percentage) };
}

Vector<KeyframeEffect::HostComputedKeyframe> KeyframeEffect::keyframesForHost()
{
    Vector<HostComputedKeyframe> result;
    for (auto& keyframe : getKeyframes()) {
        HostComputedKeyframe host;
        if (auto* offset = std::get_if<double>(&keyframe.offset))
            host.offset = *offset;
        else if (auto* range = std::get_if<TimelineRangeOffset>(&keyframe.offset))
            host.offset = makeString(range->rangeName, ' ', range->offset->toString());
        host.easing = keyframe.easing;
        host.composite = keyframe.composite;
        host.computedOffset = keyframe.computedOffset;
        for (auto& [property, value] : keyframe.styleStrings)
            host.properties.append({ nameString(property), value });
        for (auto& [name, value] : keyframe.customStyleStrings)
            host.properties.append({ name.string(), value });
        std::ranges::sort(host.properties, codePointCompareLessThan, &HostKeyframeProperty::name);
        result.append(WTF::move(host));
    }
    return result;
}

ExceptionOr<void> KeyframeEffect::setKeyframesFromHost(Document& document, Vector<HostKeyframe>&& keyframes)
{
    // https://drafts.csswg.org/web-animations-1/#processing-a-keyframes-argument

    CSSParserContext parserContext(document.cssParserContext());

    // The offsets that are numbers must be in [0, 1] and, where given, not decreasing. Where a range of the timeline is depends on
    // the timeline, so an offset in one has no order.
    Vector<KeyframeOffset> offsets;
    std::optional<double> previousOffset;
    for (auto& keyframe : keyframes) {
        KeyframeOffset offset { nullptr };
        if (keyframe.offset) {
            if (auto* number = std::get_if<double>(&*keyframe.offset))
                offset = *number;
            else if (auto parsed = keyframeOffsetFromText(std::get<String>(*keyframe.offset), parserContext))
                offset = WTF::move(*parsed);
            else
                return Exception { ExceptionCode::TypeError, "A keyframe offset is a number from 0 to 1, or the name of a timeline range and a percentage"_s };
        }
        if (auto* number = std::get_if<double>(&offset)) {
            if (std::isnan(*number) || *number < 0 || *number > 1 || (previousOffset && *number < *previousOffset))
                return Exception { ExceptionCode::TypeError, "Keyframe offsets must be between 0 and 1 and in order"_s };
            previousOffset = *number;
        }
        offsets.append(WTF::move(offset));
    }

    Vector<ParsedKeyframe> parsedKeyframes;
    for (size_t i = 0; i < keyframes.size(); ++i) {
        auto& hostKeyframe = keyframes[i];
        ParsedKeyframe parsedKeyframe;
        parsedKeyframe.offset = WTF::move(offsets[i]);
        parsedKeyframe.composite = hostKeyframe.composite;

        // No easing (a null string) is linear. An empty one was given and is not an <easing-function>: a TypeError, as for
        // {easing: ""} on the web.
        if (hostKeyframe.easing.isNull()) {
            parsedKeyframe.easing = "linear"_s;
            parsedKeyframe.timingFunction = LinearTimingFunction::create();
        } else {
            auto timingFunction = CSSPropertyParserHelpers::parseEasingFunctionDeprecated(hostKeyframe.easing, parserContext);
            if (!timingFunction)
                return Exception { ExceptionCode::TypeError, "Keyframe easing is not a timing function"_s };
            parsedKeyframe.easing = hostKeyframe.easing;
            parsedKeyframe.timingFunction = WTF::move(timingFunction);
        }

        // In the order of their names, as on the web: a longhand comes after its shorthand and wins (margin, margin-left).
        std::ranges::stable_sort(hostKeyframe.properties, codePointCompareLessThan, &HostKeyframeProperty::name);
        Ref style = parsedKeyframe.style;
        for (auto& [name, value] : hostKeyframe.properties) {
            if (isCustomPropertyName(name)) {
                style->setCustomProperty(name, value, parserContext);
                if (auto declared = style->getCustomPropertyValue(name); !declared.isNull())
                    parsedKeyframe.customStyleStrings.set(AtomString { name }, WTF::move(declared));
                continue;
            }
            auto property = keyframePropertyID(name);
            if (!property || !isAnimatableInKeyframe(*property))
                continue;
            // A value that does not parse sets nothing. getKeyframes() has a shorthand as it was given, not its longhands.
            bool didFailParsing = false;
            style->setProperty(*property, value, parserContext, IsImportant::No, &didFailParsing);
            if (!didFailParsing)
                parsedKeyframe.styleStrings.set(*property, style->getPropertyValue(*property));
        }
        parsedKeyframes.append(WTF::move(parsedKeyframe));
    }

    // An effect that no animation has yet is placed too: getKeyframes() may be asked now. With an animation the offsets are
    // computed again, for the timeline it has then.
    computeMissingKeyframeOffsets(parsedKeyframes, activeScrollTimeline().get(), protect(animation()).get());
    m_parsedKeyframes = WTF::move(parsedKeyframes);
    m_needsComputedKeyframeOffsetsUpdate = true;
    // The blending keyframes are made from the parsed ones at the next style resolution of the target.
    clearBlendingKeyframes();
    invalidate();
    // The new keyframes may set other properties than the old ones, and an "!important" declaration wins over them: the whole
    // style of the target has to be made again, not only what the animation adds to it.
    if (auto target = targetStyleable())
        protect(target->element)->invalidateStyle();
    return { };
}

} // namespace WebCore
