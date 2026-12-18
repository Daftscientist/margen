/*
 * Copyright (C) 2021 Apple Inc. All rights reserved.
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
#include "StyleAnimationCoordinator.h"

#include "AnimationEffect.h"
#include "AnimationTimeline.h"
#include "CSSAnimation.h"
#include "CSSCustomPropertyValue.h"
#include "CSSTransition.h"
#include "CommonAtomStrings.h"
#include "ContainerNodeInlines.h"
#include "DocumentAnimationExtension.h"
#include "DocumentQuirks.h"
#include "DocumentTimeline.h"
#include "Element.h"
#include "KeyframeEffect.h"
#include "KeyframeEffectStack.h"
#include "StyleAnimations.h"
#include "StyleableInlines.h"
#include "StyleChangedAnimatableProperties.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleCustomPropertyData.h"
#include "StyleInterpolation.h"
#include "StyleOriginatedAnimation.h"
#include "StyleOriginatedTimelinesController.h"
#include "StylePropertyShorthand.h"
#include "StyleResolver.h"
#include "StyleScope.h"
#include "WebAnimation.h"
#include "WebAnimationUtilities.h"
#include <ranges>

namespace WebCore {

std::unique_ptr<Style::ComputedStyle> StyleAnimationCoordinator::computeAnimatedStyle(const Styleable& styleable)
{
    std::unique_ptr<Style::ComputedStyle> animatedStyle;

    auto* effectStack = styleable.keyframeEffectStack();
    if (!effectStack)
        return animatedStyle;

    for (const auto& effect : effectStack->sortedEffects())
        effect->getAnimatedStyle(animatedStyle);

    return animatedStyle;
}

bool StyleAnimationCoordinator::computeAnimationExtent(const Styleable& styleable, LayoutRect& bounds)
{
    auto* animations = styleable.animations();
    if (!animations)
        return false;

    RefPtr<KeyframeEffect> matchingEffect = nullptr;
    for (const auto& animation : *animations) {
        if (RefPtr keyframeEffect = animation->keyframeEffect()) {
            if (animatablePropertiesContainTransformRelatedProperty(keyframeEffect->blendingKeyframes().properties()))
                matchingEffect = keyframeEffect;
        }
    }

    if (matchingEffect)
        return matchingEffect->computeExtentOfTransformAnimation(bounds);

    return true;
}

bool StyleAnimationCoordinator::isRunningAcceleratedAnimationOfProperty(const Styleable& styleable, CSSPropertyID property)
{
    auto* effectStack = styleable.keyframeEffectStack();
    return effectStack && effectStack->hasMatchingEffect([property](auto& effect) {
        return effect.isCurrentlyAffectingProperty(property, KeyframeEffect::Accelerated::Yes);
    });
}

bool StyleAnimationCoordinator::isRunningAcceleratedTransformRelatedAnimation(const Styleable& styleable)
{
    auto* effectStack = styleable.keyframeEffectStack();
    return effectStack && effectStack->hasMatchingEffect([](auto& effect) {
        return effect.isRunningAcceleratedTransformRelatedAnimation();
    });
}

bool StyleAnimationCoordinator::hasRunningAcceleratedAnimations(const Styleable& styleable)
{
    if (auto* effectStack = styleable.keyframeEffectStack()) {
        if (effectStack->hasAcceleratedEffects())
            return true;
    }

    if (auto* animations = styleable.animations()) {
        for (const auto& animation : *animations) {
            if (RefPtr keyframeEffect = animation->keyframeEffect()) {
                if (keyframeEffect->isRunningAccelerated())
                    return true;
            }
        }
    }

    return false;
}

void StyleAnimationCoordinator::animationWasAdded(const Styleable& styleable, WebAnimation& animation)
{
    styleable.ensureAnimations().add(animation);
}

static inline bool removeCSSTransitionFromMap(CSSTransition& transition, AnimatableCSSPropertyToTransitionMap& cssTransitionsByProperty)
{
    auto transitionIterator = cssTransitionsByProperty.find(transition.property());
    if (transitionIterator == cssTransitionsByProperty.end() || transitionIterator->value.ptr() != &transition)
        return false;

    cssTransitionsByProperty.remove(transitionIterator);
    return true;
}

void StyleAnimationCoordinator::removeStyleOriginatedAnimationFromListsForOwningElement(const Styleable& styleable, WebAnimation& animation)
{
    ASSERT(is<StyleOriginatedAnimation>(animation));

    if (auto* transition = dynamicDowncast<CSSTransition>(animation)) {
        if (!removeCSSTransitionFromMap(*transition, styleable.ensureRunningTransitionsByProperty()))
            removeCSSTransitionFromMap(*transition, styleable.ensureCompletedTransitionsByProperty());
    }
}

void StyleAnimationCoordinator::animationWasRemoved(const Styleable& styleable, WebAnimation& animation)
{
    styleable.ensureAnimations().remove(animation);

    // Now, if we're dealing with a CSS Transition, we remove it from the m_elementToRunningCSSTransitionByAnimatableCSSProperty map.
    // We don't need to do this for CSS Animations because their timing can be set via CSS to end, which would cause this
    // function to be called, but they should remain associated with their owning element until this is changed via a call
    // to the JS API or changing the target element's animation-name property.
    if (is<CSSTransition>(animation))
        removeStyleOriginatedAnimationFromListsForOwningElement(styleable, animation);
}

void StyleAnimationCoordinator::elementWasRemoved(const Styleable& styleable)
{
    StyleAnimationCoordinator::cancelStyleOriginatedAnimations(styleable);
    if (CheckedPtr styleOriginatedTimelinesController = DocumentAnimationExtension::styleOriginatedTimelinesController(styleable.element.document()))
        styleOriginatedTimelinesController->styleableWasRemoved(styleable);
}

OptionSet<AnimationImpact> StyleAnimationCoordinator::applyKeyframeEffects(const Styleable& styleable, Style::ComputedStyle& targetStyle, HashSet<AnimatableCSSProperty>& affectedProperties, const Style::ComputedStyle* previousLastStyleChangeEventStyle, const Style::ResolutionContext& resolutionContext)
{
    return protect(styleable.element)->ensureKeyframeEffectStack(styleable.pseudoElementIdentifier).applyKeyframeEffects(targetStyle, affectedProperties, previousLastStyleChangeEventStyle, resolutionContext);
}

void StyleAnimationCoordinator::cancelStyleOriginatedAnimations(const Styleable& styleable)
{
    // It is important we don't cancel style-originated animations when entering the page cache
    // since any JS wrapper that is kept alive in the page cache could be associated with an animation
    // that itself has not been kept alive (or rather canceled) when entering the page cache.
    if (styleable.element.document().backForwardCacheState() != Document::NotInBackForwardCache)
        return;

    StyleAnimationCoordinator::cancelStyleOriginatedAnimations(styleable, { });
    if (CheckedPtr styleOriginatedTimelinesController = DocumentAnimationExtension::styleOriginatedTimelinesController(styleable.element.document()))
        styleOriginatedTimelinesController->unregisterNamedTimelinesAssociatedWithElement(styleable);
}

void StyleAnimationCoordinator::cancelStyleOriginatedAnimations(const Styleable& styleable, const WeakStyleOriginatedAnimations& animationsToCancelSilently)
{
    if (!styleable.animations()) {
        ASSERT(!styleable.keyframeEffectStack() || !styleable.keyframeEffectStack()->cssAnimationList());
        return;
    }

    for (auto& animation : *styleable.animations()) {
        if (RefPtr styleOriginatedAnimation = dynamicDowncast<StyleOriginatedAnimation>(animation.get())) {
            styleOriginatedAnimation->cancelFromStyle(animationsToCancelSilently.contains(styleOriginatedAnimation) ? WebAnimation::Silently::Yes : WebAnimation::Silently::No);
            styleable.setLastStyleChangeEventStyle(nullptr);
        }
    }

    if (auto* effectStack = styleable.keyframeEffectStack())
        effectStack->setCSSAnimationList(std::nullopt);

    styleable.setAnimationsCreatedByMarkup({ });
}

static bool keyframesRuleExistsForAnimation(Element& element, const Style::ScopedName& animationName)
{
    return Style::resolveTreeScopedReference(element, animationName, [](const Style::Scope& scope, const Style::ScopedName& scopedName) -> bool {
        if (RefPtr resolver = scope.resolverIfExists())
            return resolver->isAnimationNameValid(scopedName.name);
        return false;
    });
}

bool StyleAnimationCoordinator::animationListContainsNewlyValidAnimation(const Styleable& styleable, const Style::Animations& animations)
{
    auto& keyframeEffectStack = styleable.ensureKeyframeEffectStack();
    if (!keyframeEffectStack.hasInvalidCSSAnimationNames())
        return false;

    for (auto& currentAnimation : animations.usedValues()) {
        if (auto keyframesName = currentAnimation.name().tryKeyframesName(); keyframesName && !keyframesName->name.isEmpty() && keyframeEffectStack.containsInvalidCSSAnimationName(keyframesName->name) && keyframesRuleExistsForAnimation(protect(styleable.element), *keyframesName))
            return true;
    }

    return false;
}

void StyleAnimationCoordinator::updateCSSAnimations(const Styleable& styleable, const Style::ComputedStyle* currentStyle, const Style::ComputedStyle& newStyle, const Style::ResolutionContext& resolutionContext, WeakStyleOriginatedAnimations& newStyleOriginatedAnimations, Style::IsInDisplayNoneTree isInDisplayNoneTree)
{
    auto& keyframeEffectStack = styleable.ensureKeyframeEffectStack();

    // Cancel all animations and disregard new ones when this element is newly getting
    // "display: none", or when it is in a display:none subtree due to an ancestor (so
    // that animations restart when the subtree becomes visible again).
    if (((!currentStyle || currentStyle->display() != Style::DisplayType::None) && newStyle.display() == Style::DisplayType::None)
        || isInDisplayNoneTree == Style::IsInDisplayNoneTree::Yes) {
        for (auto& cssAnimation : styleable.animationsCreatedByMarkup())
            cssAnimation->cancelFromStyle();
        keyframeEffectStack.setCSSAnimationList(std::nullopt);
        styleable.setAnimationsCreatedByMarkup({ });
        return;
    }

    auto& currentAnimationList = newStyle.animations();
    auto& previousAnimationList = keyframeEffectStack.cssAnimationList();
    if (!styleable.element.hasPendingKeyframesUpdate(styleable.pseudoElementIdentifier) && previousAnimationList && !previousAnimationList->isInitial() && !newStyle.animations().isInitial() && *previousAnimationList == newStyle.animations() && !animationListContainsNewlyValidAnimation(styleable, newStyle.animations()))
        return;

    CSSAnimationCollection newAnimations;
    auto& previousAnimations = styleable.animationsCreatedByMarkup();

    keyframeEffectStack.clearInvalidCSSAnimationNames();

    // https://www.w3.org/TR/css-animations-1/#animations
    // The same @keyframes rule name may be repeated within an animation-name. Changes to the animation-name update existing
    // animations by iterating over the new list of animations from last to first, and, for each animation, finding the last
    // matching animation in the list of existing animations. If a match is found, the existing animation is updated using the
    // animation properties corresponding to its position in the new list of animations, whilst maintaining its current playback
    // time as described above. The matching animation is removed from the existing list of animations such that it will not match
    // twice. If a match is not found, a new animation is created. As a result, updating animation-name from ‘a’ to ‘a, a’ will
    // cause the existing animation for ‘a’ to become the second animation in the list and a new animation will be created for the
    // first item in the list.
    if (!currentAnimationList.isInitial()) {
        for (auto& currentAnimation : currentAnimationList.usedValues() | std::views::reverse) {
            auto keyframesName = currentAnimation.name().tryKeyframesName();
            if (!keyframesName || keyframesName->name.isEmpty())
                continue;

            if (!keyframesRuleExistsForAnimation(protect(styleable.element), *keyframesName)) {
                keyframeEffectStack.addInvalidCSSAnimationName(keyframesName->name);
                continue;
            }

            auto& currentAnimationName = keyframesName->name;

            bool foundMatchingAnimation = false;
            for (auto& previousAnimation : previousAnimations) {
                if (previousAnimation->animationName() == currentAnimationName) {
                    // Timing properties or play state may have changed so we need to update the backing animation with
                    // the Animation found in the current style.
                    previousAnimation->setBackingStyleAnimation(currentAnimation, newStyle.usedZoomForLength());
                    // Keyframes may have been cleared if the @keyframes rules was changed since
                    // the last style update, so we must ensure keyframes are picked up.
                    previousAnimation->updateKeyframesIfNeeded(currentStyle, newStyle, resolutionContext);
                    newStyleOriginatedAnimations.append(previousAnimation.ptr());
                    newAnimations.add(previousAnimation);
                    // Remove the matched animation from the list of previous animations so we may not match it again.
                    previousAnimations.remove(previousAnimation);
                    foundMatchingAnimation = true;
                    break;
                }
            }

            if (!foundMatchingAnimation && isInDisplayNoneTree == Style::IsInDisplayNoneTree::No) {
                auto cssAnimation = CSSAnimation::create(styleable, Style::Animation { currentAnimation }, newStyle.usedZoomForLength(), currentStyle, newStyle, resolutionContext);
                newStyleOriginatedAnimations.append(cssAnimation.ptr());
                newAnimations.add(WTF::move(cssAnimation));
            }
        }
    }

    // Any animation found in previousAnimations but not found in newAnimations is not longer current and should be canceled.
    for (auto& previousAnimation : previousAnimations) {
        if (!newAnimations.contains(previousAnimation)) {
            if (previousAnimation->owningElement())
                previousAnimation->cancelFromStyle();
        }
    }

    styleable.setAnimationsCreatedByMarkup(WTF::move(newAnimations));

    keyframeEffectStack.setCSSAnimationList(Style::Animations { currentAnimationList });

    protect(styleable.element)->cssAnimationsDidUpdate(styleable.pseudoElementIdentifier);
}

static KeyframeEffect* keyframeEffectForElementAndProperty(const Styleable& styleable, const AnimatableCSSProperty& property)
{
    if (auto* keyframeEffectStack = styleable.keyframeEffectStack()) {
        auto& effects = keyframeEffectStack->sortedEffects();
        for (const auto& effect : effects | std::views::reverse) {
            if (effect->animatesProperty(property))
                return effect.get();
        }
    }

    return nullptr;
}

static bool propertyInStyleMatchesValueForTransitionInMap(const AnimatableCSSProperty& property, const Style::ComputedStyle& style, AnimatableCSSPropertyToTransitionMap& transitions, const Document& document)
{
    if (RefPtr transition = transitions.get(property)) {
        if (Style::Interpolation::equals(property, style, transition->targetStyle(), document))
            return true;
    }
    return false;
}

static bool transitionMatchesProperty(const Style::Transition& transition, const AnimatableCSSProperty& property, const Style::ComputedStyle& style)
{
    if (transition.isPropertyFilled())
        return false;

    return WTF::switchOn(transition.property(),
        [&](const CSS::Keyword::All&) {
            return true;
        },
        [&](const CSS::Keyword::None&) {
            return false;
        },
        [&](const Style::SingleTransitionProperty::UnknownProperty&) {
            return false;
        },
        [&](const Style::SingleTransitionProperty::CustomProperty& customProperty) {
            if (auto* propertyToMatch = std::get_if<AtomString>(&property))
                return *propertyToMatch == customProperty.value;
            return false;
        },
        [&](const Style::SingleTransitionProperty::SingleProperty& singleProperty) {
            if (auto* propertyIDToMatch = std::get_if<CSSPropertyID>(&property)) {
                auto resolvedPropertyID = CSSProperty::resolveDirectionAwareProperty(singleProperty.propertyID, style.writingMode());
                if (resolvedPropertyID == *propertyIDToMatch)
                    return true;
                for (auto longhand : shorthandForProperty(resolvedPropertyID)) {
                    auto resolvedLonghand = CSSProperty::resolveDirectionAwareProperty(longhand, style.writingMode());
                    if (resolvedLonghand == *propertyIDToMatch)
                        return true;
                }
            }
            return false;
        }
    );
}

static void compileTransitionPropertiesInStyle(const Style::ComputedStyle& style, CSSPropertiesBitSet& transitionProperties, HashSet<AtomString>& transitionCustomProperties, bool& transitionPropertiesContainAll)
{
    auto& transitions = style.transitions();
    if (transitions.isInitial()) {
        // If we don't have any transitions in the map, this means that the initial value "all 0s" was set.
        transitionPropertiesContainAll = true;
        return;
    }

    for (const auto& transition : transitions.usedValues()) {
        WTF::switchOn(transition.property(),
            [&](const CSS::Keyword::All&) {
                transitionPropertiesContainAll = true;
            },
            [&](const CSS::Keyword::None&) {
                // Do nothing.
            },
            [&](const Style::SingleTransitionProperty::UnknownProperty&) {
                // Do nothing.
            },
            [&](const Style::SingleTransitionProperty::CustomProperty& customProperty) {
                transitionCustomProperties.add(customProperty.value.value);
            },
            [&](const Style::SingleTransitionProperty::SingleProperty& singleProperty) {
                auto resolvedPropertyID = CSSProperty::resolveDirectionAwareProperty(singleProperty.propertyID, style.writingMode());
                if (isShorthand(resolvedPropertyID)) {
                    for (auto longhand : shorthandForProperty(resolvedPropertyID))
                        transitionProperties.m_properties.set(longhand);
                } else if (resolvedPropertyID != CSSPropertyInvalid)
                    transitionProperties.m_properties.set(resolvedPropertyID);
            }
        );
    }
}

static void updateCSSTransitionsForStyleableAndProperty(const Styleable& styleable, const AnimatableCSSProperty& property, const Style::ComputedStyle& currentStyle, const Style::ComputedStyle& newStyle, uint64_t generation, WeakStyleOriginatedAnimations& newStyleOriginatedAnimations)
{
    RefPtr keyframeEffect = keyframeEffectForElementAndProperty(styleable, property);
    RefPtr animation = keyframeEffect ? keyframeEffect->animation() : nullptr;

    bool isDeclarative = false;
    if (auto* styleOriginatedAnimation = dynamicDowncast<StyleOriginatedAnimation>(animation.get())) {
        if (auto owningElement = styleOriginatedAnimation->owningElement())
            isDeclarative = *owningElement == styleable;
    }

    if (animation && !isDeclarative)
        return;

    Ref document = styleable.element.document();

    auto hasMatchingTransitionProperty = false;
    auto matchingTransitionDuration = 0.0;
    std::optional<Style::Transition> matchingTransition;
    if (auto& transitions = newStyle.transitions(); !transitions.isInitial()) {
        for (auto& transition : transitions.usedValues()) {
            if (transitionMatchesProperty(transition, property, newStyle)) {
                hasMatchingTransitionProperty = true;
                matchingTransition = transition;
                matchingTransitionDuration = std::max(0.0, matchingTransition->duration().value) + matchingTransition->delay().value;
            }
        }
    } else if (!document->quirks().needsResettingTransitionCancelsRunningTransitionQuirk()) {
        // If we don't have any transitions in the map, this means that the initial value "all 0s" was set
        // and thus all properties match.
        hasMatchingTransitionProperty = true;
    }

    // https://drafts.csswg.org/css-transitions-1/#before-change-style
    // Define the before-change style as the computed values of all properties on the element as of the previous style change event, except with
    // any styles derived from declarative animations such as CSS Transitions, CSS Animations, and SMIL Animations updated to the current time.
    auto beforeChangeStyle = [&]() -> const Style::ComputedStyle {
        if (auto* lastStyleChangeEventStyle = styleable.lastStyleChangeEventStyle()) {
            auto style = Style::ComputedStyle::clone(*lastStyleChangeEventStyle);
            if (auto* keyframeEffectStack = styleable.keyframeEffectStack()) {
                for (const auto& effect : keyframeEffectStack->sortedEffects()) {
                    if (effect->animatesProperty(property))
                        protect(*effect)->apply(style, { nullptr });
                }
            }
            return style;
        }
        return Style::ComputedStyle::clone(currentStyle);
    }();

    // https://drafts.csswg.org/css-transitions-1/#after-change-style
    // Likewise, define the after-change style as the computed values of all properties on the element based on the information known at the start
    // of that style change event, but using the computed values of the animation-* properties from the before-change style, excluding any styles
    // from CSS Transitions in the computation, and inheriting from the after-change style of the parent. Note that this means the after-change
    // style does not differ from the before-change style due to newly created or canceled CSS Animations.
    auto afterChangeStyle = [&]() -> const Style::ComputedStyle {
        if (is<CSSAnimation>(animation) && animation->isRelevant()) {
            auto animatedStyle = Style::ComputedStyle::clone(newStyle);
            animation->resolve(animatedStyle, { nullptr });
            return animatedStyle;
        }

        return Style::ComputedStyle::clone(newStyle);
    }();

    auto allowsDiscreteTransitions = matchingTransition && matchingTransition->behavior() == TransitionBehavior::AllowDiscrete;
    auto propertyCanBeInterpolated = [&](const AnimatableCSSProperty& property, const Style::ComputedStyle& a, const Style::ComputedStyle& b) {
        return allowsDiscreteTransitions || Style::Interpolation::canInterpolate(property, a, b, document.get());
    };

    auto createCSSTransition = [&](const Style::ComputedStyle& oldStyle, Seconds delay, Seconds duration, const Style::ComputedStyle& reversingAdjustedStartStyle, double reversingShorteningFactor) {
        auto cssTransition = CSSTransition::create(styleable, property, generation, *matchingTransition, oldStyle, afterChangeStyle, delay, duration, reversingAdjustedStartStyle, reversingShorteningFactor);
        newStyleOriginatedAnimations.append(cssTransition.ptr());
        styleable.ensureRunningTransitionsByProperty().set(property, WTF::move(cssTransition));
    };

    bool hasRunningTransition = styleable.hasRunningTransitionForProperty(property);
    if (!hasRunningTransition
        && hasMatchingTransitionProperty && matchingTransitionDuration > 0
        && !Style::Interpolation::equals(property, beforeChangeStyle, afterChangeStyle, document.get())
        && propertyCanBeInterpolated(property, beforeChangeStyle, afterChangeStyle)
        && !propertyInStyleMatchesValueForTransitionInMap(property, afterChangeStyle, styleable.ensureCompletedTransitionsByProperty(), document.get())) {
        // 1. If all of the following are true:
        //   - the element does not have a running transition for the property,
        //   - the before-change style is different from and can be interpolated with the after-change style for that property,
        //   - the element does not have a completed transition for the property or the end value of the completed transition is different from the after-change style for the property,
        //   - there is a matching transition-property value, and
        //   - the combined duration is greater than 0s,

        // then implementations must remove the completed transition (if present) from the set of completed transitions
        styleable.ensureCompletedTransitionsByProperty().remove(property);

        // and start a transition whose:
        //   - start time is the time of the style change event plus the matching transition delay,
        //   - end time is the start time plus the matching transition duration,
        //   - start value is the value of the transitioning property in the before-change style,
        //   - end value is the value of the transitioning property in the after-change style,
        //   - reversing-adjusted start value is the same as the start value, and
        //   - reversing shortening factor is 1.
        ASSERT(matchingTransition);
        auto delay = Seconds(matchingTransition->delay().value);
        auto duration = Seconds(matchingTransition->duration().value);
        auto& reversingAdjustedStartStyle = beforeChangeStyle;
        auto reversingShorteningFactor = 1;
        createCSSTransition(beforeChangeStyle, delay, duration, reversingAdjustedStartStyle, reversingShorteningFactor);
        ASSERT(styleable.hasRunningTransitionForProperty(property));
        hasRunningTransition = true;
    } else if (styleable.hasCompletedTransitionForProperty(property) && !propertyInStyleMatchesValueForTransitionInMap(property, afterChangeStyle, styleable.ensureCompletedTransitionsByProperty(), document)) {
        // 2. Otherwise, if the element has a completed transition for the property and the end value of the completed transition is different from
        //    the after-change style for the property, then implementations must remove the completed transition from the set of completed transitions.
        styleable.ensureCompletedTransitionsByProperty().remove(property);
    }

    if (!hasMatchingTransitionProperty) {
        // 3. If the element has a running transition or completed transition for the property, and there is not a matching transition-property
        //    value, then implementations must cancel the running transition or remove the completed transition from the set of completed transitions.
        if (hasRunningTransition)
            styleable.ensureRunningTransitionsByProperty().take(property)->cancelFromStyle();
        else if (styleable.hasCompletedTransitionForProperty(property))
            styleable.ensureCompletedTransitionsByProperty().remove(property);
        return;
    }

    ASSERT(hasMatchingTransitionProperty);
    if (hasRunningTransition && !propertyInStyleMatchesValueForTransitionInMap(property, afterChangeStyle, styleable.ensureRunningTransitionsByProperty(), document)) {
        auto previouslyRunningTransition = styleable.ensureRunningTransitionsByProperty().take(property);
        auto previouslyRunningTransitionCurrentStyle = [&] {
            if (auto* lastStyleChangeEventStyle = styleable.lastStyleChangeEventStyle()) {
                auto style = Style::ComputedStyle::clone(*lastStyleChangeEventStyle);
                ASSERT(previouslyRunningTransition->keyframeEffect());
                protect(*previouslyRunningTransition->keyframeEffect())->apply(style, { nullptr });
                return style;
            }
            return Style::ComputedStyle::clone(currentStyle);
        }();
        // 4. If the element has a running transition for the property, there is a matching transition-property value, and the end value of the running
        //    transition is not equal to the value of the property in the after-change style, then:
        if (Style::Interpolation::equals(property, previouslyRunningTransitionCurrentStyle, afterChangeStyle, document) || !propertyCanBeInterpolated(property, currentStyle, afterChangeStyle)) {
            // 1. If the current value of the property in the running transition is equal to the value of the property in the after-change style,
            //    or if these two values cannot be interpolated, then implementations must cancel the running transition.
            previouslyRunningTransition->cancelFromStyle();
        } else if (matchingTransitionDuration <= 0.0 || !propertyCanBeInterpolated(property, previouslyRunningTransitionCurrentStyle, afterChangeStyle)) {
            // 2. Otherwise, if the combined duration is less than or equal to 0s, or if the current value of the property in the running transition
            //    cannot be interpolated with the value of the property in the after-change style, then implementations must cancel the running transition.
            previouslyRunningTransition->cancelFromStyle();
        } else if (Style::Interpolation::equals(property, previouslyRunningTransition->reversingAdjustedStartStyle(), afterChangeStyle, document)) {
            // 3. Otherwise, if the reversing-adjusted start value of the running transition is the same as the value of the property in the after-change
            //    style (see the section on reversing of transitions for why these case exists), implementations must cancel the running transition
            //    and start a new transition whose:
            //   - reversing-adjusted start value is the end value of the running transition,
            //   - reversing shortening factor is the absolute value, clamped to the range [0, 1], of the sum of:
            //       1. the output of the timing function of the old transition at the time of the style change event, times the reversing shortening factor of the old transition
            //       2. 1 minus the reversing shortening factor of the old transition.
            //   - start time is the time of the style change event plus:
            //       1. if the matching transition delay is nonnegative, the matching transition delay, or
            //       2. if the matching transition delay is negative, the product of the new transition’s reversing shortening factor and the matching transition delay,
            //   - end time is the start time plus the product of the matching transition duration and the new transition’s reversing shortening factor,
            //   - start value is the current value of the property in the running transition,
            //   - end value is the value of the property in the after-change style
            ASSERT(matchingTransition);
            auto& reversingAdjustedStartStyle = previouslyRunningTransition->targetStyle();
            double transformedProgress = 1;
            if (RefPtr effect = previouslyRunningTransition->effect()) {
                if (auto computedTimingProgress = effect->getComputedTiming().progress)
                    transformedProgress = *computedTimingProgress;
            }
            auto reversingShorteningFactor = std::max(std::min(((transformedProgress * previouslyRunningTransition->reversingShorteningFactor()) + (1 - previouslyRunningTransition->reversingShorteningFactor())), 1.0), 0.0);
            auto delay = matchingTransition->delay().value < 0 ? Seconds(matchingTransition->delay().value) * reversingShorteningFactor : Seconds(matchingTransition->delay().value);
            auto duration = Seconds(matchingTransition->duration().value) * reversingShorteningFactor;

            previouslyRunningTransition->cancelFromStyle();
            createCSSTransition(beforeChangeStyle, delay, duration, reversingAdjustedStartStyle, reversingShorteningFactor);
        } else {
            // 4. Otherwise, implementations must cancel the running transition and start a new transition whose:
            //   - start time is the time of the style change event plus the matching transition delay,
            //   - end time is the start time plus the matching transition duration,
            //   - start value is the current value of the property in the running transition,
            //   - end value is the value of the property in the after-change style,
            //   - reversing-adjusted start value is the same as the start value, and
            //   - reversing shortening factor is 1.
            ASSERT(matchingTransition);
            auto delay = Seconds(matchingTransition->delay().value);
            auto duration = Seconds(matchingTransition->duration().value);
            auto& reversingAdjustedStartStyle = currentStyle;
            auto reversingShorteningFactor = 1;
            previouslyRunningTransition->cancelFromStyle();
            createCSSTransition(previouslyRunningTransitionCurrentStyle, delay, duration, reversingAdjustedStartStyle, reversingShorteningFactor);
        }
    }
}

void StyleAnimationCoordinator::updateCSSTransitions(const Styleable& styleable, const Style::ComputedStyle& currentStyle, const Style::ComputedStyle& newStyle, WeakStyleOriginatedAnimations& newStyleOriginatedAnimations)
{
    // In case this element previous had "display: none" we can stop considering transitions altogether.
    if (currentStyle.display() == Style::DisplayType::None)
        return;

    // In case this element is newly getting a "display: none" we need to cancel all of its transitions and disregard new ones,
    // unless it will transition the "display" property itself.
    if (!currentStyle.transitions().isInitial() && currentStyle.display() != Style::DisplayType::None && newStyle.display() == Style::DisplayType::None && !styleHasDisplayTransition(newStyle, protect(styleable.element))) {
        if (styleable.hasRunningTransitions()) {
            auto runningTransitions = styleable.ensureRunningTransitionsByProperty();
            for (const auto& cssTransitionsByAnimatableCSSPropertyMapItem : runningTransitions)
                protect(cssTransitionsByAnimatableCSSPropertyMapItem.value)->cancelFromStyle();
        }
        return;
    }

    // Section 3 "Starting of transitions" from the CSS Transitions Level 1 specification.
    // https://drafts.csswg.org/css-transitions-1/#starting

    // The transition generation of the transitions this style change event creates: one more than the last event's.
    // Only its order matters (transitions of an owning element sort by it), so it is a count, not a time read from a
    // clock. Style is resolved on the engine thread only.
    static uint64_t lastTransitionGeneration;
    auto generation = ++lastTransitionGeneration;

    // First, let's compile the list of all CSS properties found in the current style and the after-change style.
    bool transitionPropertiesContainAll = false;
    CSSPropertiesBitSet transitionProperties;
    HashSet<AtomString> transitionCustomProperties;
    compileTransitionPropertiesInStyle(currentStyle, transitionProperties, transitionCustomProperties, transitionPropertiesContainAll);
    compileTransitionPropertiesInStyle(newStyle, transitionProperties, transitionCustomProperties, transitionPropertiesContainAll);

    if (transitionPropertiesContainAll) {
        auto addProperty = [&](const AnimatableCSSProperty& property) {
            WTF::switchOn(property,
                [&](CSSPropertyID propertyId) {
                    if (isShorthand(propertyId)) {
                        for (auto longhand : shorthandForProperty(propertyId))
                            transitionProperties.m_properties.set(longhand);
                    } else if (propertyId != CSSPropertyInvalid)
                        transitionProperties.m_properties.set(propertyId);
                },
                [&](const AtomString&) { }
            );
        };

        const Style::ComputedStyle* targetStyle = &currentStyle;
        if (auto* lastStyleChangeEventStyle = styleable.lastStyleChangeEventStyle())
            targetStyle = lastStyleChangeEventStyle;

        auto collectionQuirks = [&] {
            EnumSet<Style::AnimatablePropertiesCollectionQuirks> quirks;
            if (protect(styleable.element.document())->quirks().shouldComparareUsedValuesForBorderWidthForTriggeringTransitions())
                quirks.add(Style::AnimatablePropertiesCollectionQuirks::ComparareUsedValuesForBorderWidth);
            return quirks;
        }();

        Style::conservativelyCollectChangedAnimatableProperties(*targetStyle, newStyle, transitionProperties, collectionQuirks);

        // When we have keyframeEffectStack, it can affect on properties. So we just add them.
        if (styleable.keyframeEffectStack()) {
            for (const auto& effect : styleable.keyframeEffectStack()->sortedEffects()) {
                for (const auto& property : effect->animatedProperties())
                    addProperty(property);
                if (RefPtr transition = dynamicDowncast<CSSTransition>(effect->animation()))
                    addProperty(transition->property());
            }
        }

        if (auto* properties = styleable.element.runningTransitionsByProperty(styleable.pseudoElementIdentifier)) {
            for (const auto& [property, transition] : *properties)
                addProperty(property);
        }
        if (auto* properties = styleable.element.completedTransitionsByProperty(styleable.pseudoElementIdentifier)) {
            for (const auto& [property, transition] : *properties)
                addProperty(property);
        }

        auto gatherAnimatableCustomProperties = [&](const Style::CustomPropertyData& customPropertyData) {
            if (!customPropertyData.mayHaveAnimatableProperties())
                return;

            customPropertyData.forEach([&](auto& customPropertyAndValuePair) {
                auto [customProperty, customPropertyValue] = customPropertyAndValuePair;
                if (customPropertyValue->isAnimatable())
                    transitionCustomProperties.add(customProperty);
                return IterationStatus::Continue;
            });
        };
        gatherAnimatableCustomProperties(protect(currentStyle.inheritedCustomProperties()));
        gatherAnimatableCustomProperties(protect(currentStyle.nonInheritedCustomProperties()));
        gatherAnimatableCustomProperties(protect(newStyle.inheritedCustomProperties()));
        gatherAnimatableCustomProperties(protect(newStyle.nonInheritedCustomProperties()));
    }

    transitionProperties.m_properties.forEachSetBit([&](unsigned index) {
        CSSPropertyID propertyId = static_cast<CSSPropertyID>(index);
        if (isShorthand(propertyId))
            return;
        updateCSSTransitionsForStyleableAndProperty(styleable, propertyId, currentStyle, newStyle, generation, newStyleOriginatedAnimations);
    });
    for (auto& customProperty : transitionCustomProperties)
        updateCSSTransitionsForStyleableAndProperty(styleable, customProperty, currentStyle, newStyle, generation, newStyleOriginatedAnimations);
}

void StyleAnimationCoordinator::updateCSSScrollTimelines(const Styleable& styleable, const Style::ComputedStyle* currentStyle, const Style::ComputedStyle& afterChangeStyle)
{
    if (currentStyle && currentStyle->scrollTimelines() == afterChangeStyle.scrollTimelines())
        return;

    CheckedRef styleOriginatedTimelinesController = DocumentAnimationExtension::ensureStyleOriginatedTimelinesController(protect(styleable.element.document()).get());

    HashSet<AtomString> registeredScrollTimelineNames;

    for (auto& scrollTimeline : afterChangeStyle.scrollTimelines().usedValues()) {
        WTF::switchOn(scrollTimeline.name(),
            [](CSS::Keyword::None) {
                // Nothing to register.
            },
            [&](const Style::CustomIdent& identifier) {
                styleOriginatedTimelinesController->registerNamedScrollTimeline(identifier.value, styleable, scrollTimeline.axis());
                registeredScrollTimelineNames.add(identifier.value);
            }
        );
    }

    if (!currentStyle)
        return;

    for (auto& previousScrollTimeline : currentStyle->scrollTimelines().usedValues()) {
        WTF::switchOn(previousScrollTimeline.name(),
            [](CSS::Keyword::None) {
                // Nothing to unregister.
            },
            [&](const Style::CustomIdent& identifier) {
                if (!registeredScrollTimelineNames.contains(identifier.value))
                    styleOriginatedTimelinesController->unregisterNamedTimeline(identifier.value, styleable);
            }
        );
    }
};

void StyleAnimationCoordinator::updateCSSViewTimelines(const Styleable& styleable, const Style::ComputedStyle* currentStyle, const Style::ComputedStyle& afterChangeStyle)
{
    if (currentStyle && currentStyle->viewTimelines() == afterChangeStyle.viewTimelines())
        return;

    CheckedRef styleOriginatedTimelinesController = DocumentAnimationExtension::ensureStyleOriginatedTimelinesController(protect(styleable.element.document()).get());

    HashSet<AtomString> registeredViewTimelineNames;

    for (auto& viewTimeline : afterChangeStyle.viewTimelines().usedValues()) {
        WTF::switchOn(viewTimeline.name(),
            [](CSS::Keyword::None) {
                // Nothing to register.
            },
            [&](const Style::CustomIdent& identifier) {
                styleOriginatedTimelinesController->registerNamedViewTimeline(identifier.value, styleable, viewTimeline.axis(), viewTimeline.inset());
                registeredViewTimelineNames.add(identifier.value);
            }
        );
    }

    if (!currentStyle)
        return;

    for (auto& previousViewTimeline : currentStyle->viewTimelines().usedValues()) {
        WTF::switchOn(previousViewTimeline.name(),
            [](CSS::Keyword::None) {
                // Nothing to unregister.
            },
            [&](const Style::CustomIdent& identifier) {
                if (!registeredViewTimelineNames.contains(identifier.value))
                    styleOriginatedTimelinesController->unregisterNamedTimeline(identifier.value, styleable);
            }
        );
    }
};

} // namespace WebCore
