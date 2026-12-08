// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"

#include "DOMAnimationLayer.h"
#include "DOMLayerRegistry.h"
#include "DocumentAnimationExtension.h"
#include "Element.h"
#include "ElementAnimationRareData.h"
#include "GetAnimationsOptions.h"
#include "KeyframeEffectStack.h"
#include "ShadowRoot.h"
#include "StyleComputedStyle.h"
#include "WebAnimation.h"
#include "WebAnimationTypes.h"

namespace WebCore {

// G3 N1 (D12): the animation-typed members of Element, defined in the animation layer. dom/Element.cpp does not call any of
// them: the animation data hangs off ElementRareData's extension slot (ElementExtensionSlot::Animation, owned by the
// animation layer's ElementAnimationExtension), and the layer reaches it through these members. Their bodies are the
// ones Element.cpp ran over ElementRareData's map, unchanged apart from the slot lookup.

static ElementAnimationExtension* animationExtensionOf(const Element& element)
{
    return static_cast<ElementAnimationExtension*>(element.elementExtension(ElementExtensionSlot::Animation));
}

bool Element::mayHaveKeyframeEffects() const
{
    auto* extension = animationExtensionOf(*this);
    return extension && extension->hasAnimationRareData();
}

ElementAnimationRareData* Element::animationRareData(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier) const
{
    ASSERT(!pseudoElementIdentifier || pseudoElementIdentifier->type != PseudoElementType::UserAgentPartFallback);
    auto* extension = animationExtensionOf(*this);
    return extension ? extension->animationRareData(pseudoElementIdentifier) : nullptr;
}

ElementAnimationRareData& Element::ensureAnimationRareData(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
{
    ASSERT(!pseudoElementIdentifier || pseudoElementIdentifier->type != PseudoElementType::UserAgentPartFallback);
    return static_cast<ElementAnimationExtension&>(ensureElementExtension(ElementExtensionSlot::Animation)).ensureAnimationRareData(pseudoElementIdentifier);
}

KeyframeEffectStack* Element::keyframeEffectStack(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier) const
{
    if (auto* animationData = animationRareData(pseudoElementIdentifier))
        return animationData->keyframeEffectStack();
    return nullptr;
}

KeyframeEffectStack& Element::ensureKeyframeEffectStack(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
{
    return ensureAnimationRareData(pseudoElementIdentifier).ensureKeyframeEffectStack();
}

bool Element::hasKeyframeEffects(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier) const
{
    if (auto* animationData = animationRareData(pseudoElementIdentifier)) {
        if (auto* keyframeEffectStack = animationData->keyframeEffectStack())
            return keyframeEffectStack->hasEffects();
    }
    return false;
}

const AnimationCollection* Element::animations(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier) const
{
    if (auto* animationData = animationRareData(pseudoElementIdentifier))
        return &animationData->animations();
    return nullptr;
}

bool Element::hasCompletedTransitionForProperty(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier, const AnimatableCSSProperty& property) const
{
    if (auto* animationData = animationRareData(pseudoElementIdentifier))
        return animationData->completedTransitionsByProperty().contains(property);
    return false;
}

bool Element::hasRunningTransitionForProperty(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier, const AnimatableCSSProperty& property) const
{
    if (auto* animationData = animationRareData(pseudoElementIdentifier))
        return animationData->runningTransitionsByProperty().contains(property);
    return false;
}

bool Element::hasRunningTransitions(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier) const
{
    if (auto* animationData = animationRareData(pseudoElementIdentifier))
        return !animationData->runningTransitionsByProperty().isEmpty();
    return false;
}

const AnimatableCSSPropertyToTransitionMap* Element::completedTransitionsByProperty(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier) const
{
    if (auto* animationData = animationRareData(pseudoElementIdentifier))
        return &animationData->completedTransitionsByProperty();
    return nullptr;
}

const AnimatableCSSPropertyToTransitionMap* Element::runningTransitionsByProperty(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier) const
{
    if (auto* animationData = animationRareData(pseudoElementIdentifier))
        return &animationData->runningTransitionsByProperty();
    return nullptr;
}

AnimationCollection& Element::ensureAnimations(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
{
    return ensureAnimationRareData(pseudoElementIdentifier).animations();
}

CSSAnimationCollection& Element::animationsCreatedByMarkup(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
{
    return ensureAnimationRareData(pseudoElementIdentifier).animationsCreatedByMarkup();
}

void Element::setAnimationsCreatedByMarkup(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier, CSSAnimationCollection&& animations)
{
    if (animations.isEmpty() && !animationRareData(pseudoElementIdentifier))
        return;
    ensureAnimationRareData(pseudoElementIdentifier).setAnimationsCreatedByMarkup(WTF::move(animations));
}

AnimatableCSSPropertyToTransitionMap& Element::ensureCompletedTransitionsByProperty(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
{
    return ensureAnimationRareData(pseudoElementIdentifier).completedTransitionsByProperty();
}

AnimatableCSSPropertyToTransitionMap& Element::ensureRunningTransitionsByProperty(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
{
    return ensureAnimationRareData(pseudoElementIdentifier).runningTransitionsByProperty();
}

const Style::ComputedStyle* Element::lastStyleChangeEventStyle(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier) const
{
    if (auto* animationData = animationRareData(pseudoElementIdentifier))
        return animationData->lastStyleChangeEventStyle();
    return nullptr;
}

void Element::setLastStyleChangeEventStyle(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier, std::unique_ptr<const Style::ComputedStyle>&& style)
{
    if (auto* animationData = animationRareData(pseudoElementIdentifier))
        animationData->setLastStyleChangeEventStyle(WTF::move(style));
    else if (style)
        ensureAnimationRareData(pseudoElementIdentifier).setLastStyleChangeEventStyle(WTF::move(style));
}

bool Element::hasPropertiesOverridenAfterAnimation(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier) const
{
    if (auto* animationData = animationRareData(pseudoElementIdentifier))
        return animationData->hasPropertiesOverridenAfterAnimation();
    return false;
}

void Element::setHasPropertiesOverridenAfterAnimation(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier, bool value)
{
    if (auto* animationData = animationRareData(pseudoElementIdentifier)) {
        animationData->setHasPropertiesOverridenAfterAnimation(value);
        return;
    }
    if (value)
        ensureAnimationRareData(pseudoElementIdentifier).setHasPropertiesOverridenAfterAnimation(true);
}

void Element::cssAnimationsDidUpdate(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
{
    ensureAnimationRareData(pseudoElementIdentifier).cssAnimationsDidUpdate();
}

void Element::keyframesRuleDidChange(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
{
    ensureAnimationRareData(pseudoElementIdentifier).keyframesRuleDidChange();
}

bool Element::hasPendingKeyframesUpdate(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier) const
{
    auto* data = animationRareData(pseudoElementIdentifier);
    return data && data->hasPendingKeyframesUpdate();
}

// Element::getAnimations() is the layer's operation: it needs complete animation types for its return value.
Vector<Ref<WebAnimation>> Element::getAnimations(const std::optional<GetAnimationsOptions>& options)
{
    return DOMLayerRegistry::animation().getAnimations(*this, options);
}

// G3 N2 (D12): ShadowRoot::getAnimations() is the layer's operation for the same reason (the complete animation types for its
// return value); the body is the document's matching animations whose target is contained in the shadow root.
Vector<Ref<WebAnimation>> ShadowRoot::getAnimations()
{
    return DOMLayerRegistry::animation().getAnimations(*this);
}

} // namespace WebCore
