// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "DocumentAnimationExtension.h"

#include "AnimationEffect.h"
#include "AnimationTimelinesController.h"
#include "CSSAnimation.h"
#include "ContainerNodeInlines.h"
#include "DOMLayerRegistry.h"
#include "Document.h"
#include "DocumentTimeline.h"
#include "Element.h"
#include "ElementInlines.h"
#include "GetAnimationsOptions.h"
#include "HTMLFrameOwnerElement.h"
#include "KeyframeEffect.h"
#include "KeyframeEffectStack.h"
#include "RenderBlockFlow.h"
#include "RenderElement.h"
#include "ScrollTimeline.h"
#include "ShadowRoot.h"
#include "StyleOriginatedAnimation.h"
#include "StyleOriginatedTimelinesController.h"
#include "Styleable.h"
#include "StyleableInlines.h"
#include "WebAnimation.h"
#include "WebAnimationUtilities.h"
#include <wtf/NeverDestroyed.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(DocumentAnimationExtension);
WTF_MAKE_TZONE_ALLOCATED_IMPL(ElementAnimationExtension);

static DocumentAnimationExtension::Resolver documentResolver;
static ElementAnimationExtension::Resolver elementResolver;

// DocumentAnimationExtension: the three members of Document, created as Document creates them.

DocumentAnimationExtension::DocumentAnimationExtension(Document& document)
    : m_document(document)
{
}

DocumentAnimationExtension::~DocumentAnimationExtension() = default;

DocumentTimeline& DocumentAnimationExtension::timeline()
{
    if (!m_timeline)
        m_timeline = DocumentTimeline::create(m_document.get());

    return *m_timeline;
}

AnimationTimelinesController& DocumentAnimationExtension::ensureTimelinesController()
{
    if (!m_timelinesController)
        lazyInitialize(m_timelinesController, makeUnique<AnimationTimelinesController>(m_document.get()));
    return *m_timelinesController.get();
}

bool DocumentAnimationExtension::hasProgressBasedScrollDrivenAnimation() const
{
    return m_timelinesController && m_timelinesController->hasProgressBasedScrollDrivenAnimation();
}

StyleOriginatedTimelinesController& DocumentAnimationExtension::ensureStyleOriginatedTimelinesController()
{
    if (!m_styleOriginatedTimelinesController)
        lazyInitialize(m_styleOriginatedTimelinesController, makeUnique<StyleOriginatedTimelinesController>());
    return *m_styleOriginatedTimelinesController.get();
}

void DocumentAnimationExtension::detachFromDocument()
{
    if (m_timelinesController)
        m_timelinesController->detachFromDocument();

    m_timeline = nullptr;
}

void DocumentAnimationExtension::documentDidResolveStyle()
{
    if (CheckedPtr styleOriginatedTimelinesController = m_styleOriginatedTimelinesController.get())
        styleOriginatedTimelinesController->documentDidResolveStyle();
}

void DocumentAnimationExtension::setResolver(Resolver resolver)
{
    ASSERT(resolver);
    ASSERT(!documentResolver || documentResolver == resolver);
    documentResolver = resolver;
}

DocumentAnimationExtension* DocumentAnimationExtension::resolve(Document& document)
{
    return documentResolver ? documentResolver(document) : nullptr;
}

// Transitional (G3 D15): Document's own members until D1 moves them into the extension and installs the resolver.

DocumentTimeline* DocumentAnimationExtension::existingTimeline(Document& document)
{
    if (auto* extension = resolve(document))
        return extension->existingTimeline();
    return document.existingTimeline();
}

AnimationTimelinesController* DocumentAnimationExtension::timelinesController(Document& document)
{
    if (auto* extension = resolve(document))
        return extension->timelinesController();
    return document.timelinesController();
}

StyleOriginatedTimelinesController* DocumentAnimationExtension::styleOriginatedTimelinesController(Document& document)
{
    if (auto* extension = resolve(document))
        return extension->styleOriginatedTimelinesController();
    return document.styleOriginatedTimelinesController();
}

// ElementAnimationExtension: ElementRareData's animation map.

ElementAnimationExtension::ElementAnimationExtension() = default;

ElementAnimationExtension::~ElementAnimationExtension() = default;

ElementAnimationRareData* ElementAnimationExtension::animationRareData(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier) const
{
    return m_animationRareData.get(pseudoElementIdentifier);
}

ElementAnimationRareData& ElementAnimationExtension::ensureAnimationRareData(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
{
    if (auto* animationRareData = this->animationRareData(pseudoElementIdentifier))
        return *animationRareData;

    auto result = m_animationRareData.add(pseudoElementIdentifier, makeUnique<ElementAnimationRareData>());
    ASSERT(result.isNewEntry);
    return *result.iterator->value.get();
}

void ElementAnimationExtension::setResolver(Resolver resolver)
{
    ASSERT(resolver);
    ASSERT(!elementResolver || elementResolver == resolver);
    elementResolver = resolver;
}

ElementAnimationExtension* ElementAnimationExtension::resolve(const Element& element)
{
    return elementResolver ? elementResolver(element) : nullptr;
}

// DocumentAnimationLayer.

DocumentAnimationLayer& DocumentAnimationLayer::singleton()
{
    static NeverDestroyed<DocumentAnimationLayer> layer;
    return layer;
}

std::unique_ptr<DocumentExtension> DocumentAnimationLayer::createDocumentExtension(Document& document)
{
    return makeUnique<DocumentAnimationExtension>(document);
}

std::unique_ptr<ElementExtension> DocumentAnimationLayer::createElementExtension(Element&)
{
    return makeUnique<ElementAnimationExtension>();
}

DocumentTimeline* DocumentAnimationLayer::timeline(Document& document)
{
    if (auto* extension = DocumentAnimationExtension::resolve(document))
        return &extension->timeline();
    // Transitional (D15): Document still owns its timeline. D1 makes Document::timeline() call this operation and
    // must install the resolver in the same change, or this fallback would call back into the operation.
    return &document.timeline();
}

// Document::matchingAnimations as it is today.
static Vector<Ref<WebAnimation>> matchingAnimations(Document& document, NOESCAPE const Function<bool(Element&)>& function)
{
    // For the list of animations to be current, we need to account for any pending CSS changes,
    // such as updates to CSS Animations and CSS Transitions. This requires updating layout as
    // well since resolving layout-dependent media queries could yield animations.
    if (RefPtr owner = document.ownerElement())
        protect(owner->document())->updateLayout();
    document.updateStyleIfNeeded();

    Vector<Ref<WebAnimation>> animations;

    auto effectCanBeListed = [&](AnimationEffect* effect) {
        if (auto* keyframeEffect = dynamicDowncast<KeyframeEffect>(effect)) {
            RefPtr target = keyframeEffect->target();
            return target && target->isConnected() && &target->document() == &document && function(*target);
        }

        return false;
    };

    for (auto& animation : WebAnimation::instances()) {
        if (animation->isRelevant() && effectCanBeListed(protect(animation->effect())))
            animations.append(animation);
    }

    std::ranges::stable_sort(animations, [](auto& lhs, auto& rhs) {
        return compareAnimationsByCompositeOrder(lhs, rhs);
    });

    return animations;
}

Vector<Ref<WebAnimation>> DocumentAnimationLayer::getAnimations(Document& document)
{
    return matchingAnimations(document, [](Element& target) {
        return !target.containingShadowRoot();
    });
}

Vector<Ref<WebAnimation>> DocumentAnimationLayer::getAnimations(ShadowRoot& shadowRoot)
{
    return matchingAnimations(protect(shadowRoot.document()), [&](Element& target) {
        return target.containingShadowRoot() == &shadowRoot;
    });
}

// The keyframe effect stack of `element` itself (no pseudo-element), from the extension when N1 has installed
// the element slot, else Element's accessor.
static KeyframeEffectStack* keyframeEffectStack(Element& element)
{
    if (auto* extension = ElementAnimationExtension::resolve(element)) {
        if (auto* animationData = extension->animationRareData({ }))
            return animationData->keyframeEffectStack();
        return nullptr;
    }
    return element.keyframeEffectStack({ });
}

// Element::getAnimations as it is today.
Vector<Ref<WebAnimation>> DocumentAnimationLayer::getAnimations(Element& element, const std::optional<GetAnimationsOptions>& options)
{
    // If we are to return animations in the subtree, we can get all of the document's animations and filter
    // animations targeting that are not registered on this element, one of its pseudo elements or a child's
    // pseudo element.
    Ref document = element.document();
    if (options && options->subtree) {
        return matchingAnimations(document, [&](Element& target) {
            return element.contains(&target);
        });
    }

    // For the list of animations to be current, we need to account for any pending CSS changes,
    // such as updates to CSS Animations and CSS Transitions. This requires updating layout as
    // well since resolving layout-dependent media queries could yield animations.
    // FIXME: We might be able to use Style::Extractor which is more optimized.
    if (RefPtr owner = document->ownerElement())
        protect(owner->document())->updateLayout();
    document->updateStyleIfNeeded();

    Vector<Ref<WebAnimation>> animations;
    if (auto* effectStack = keyframeEffectStack(element)) {
        for (auto& effect : effectStack->sortedEffects()) {
            if (effect->animation()->isRelevant())
                animations.append(protect(*effect->animation()));
        }
    }
    return animations;
}

void DocumentAnimationLayer::elementWasRemoved(Element& element)
{
    Styleable::fromElement(element).elementWasRemoved();
}

void DocumentAnimationLayer::detachFromDocument(Document& document)
{
    if (auto* extension = DocumentAnimationExtension::resolve(document)) {
        extension->detachFromDocument();
        return;
    }
    // Transitional (D15): Document releases its own m_timeline after this.
    if (CheckedPtr timelinesController = document.timelinesController())
        timelinesController->detachFromDocument();
}

void DocumentAnimationLayer::documentDidResolveStyle(Document& document)
{
    if (CheckedPtr styleOriginatedTimelinesController = DocumentAnimationExtension::styleOriginatedTimelinesController(document))
        styleOriginatedTimelinesController->documentDidResolveStyle();
}

// The animation loop of ContentVisibilityDocumentState::updateAnimations; the skipped-state guard stays there.
void DocumentAnimationLayer::contentVisibilityDidRevealSubtree(const Element& root)
{
    for (auto& animation : WebAnimation::instances()) {
        RefPtr styleOriginatedAnimation = dynamicDowncast<StyleOriginatedAnimation>(animation.get());
        if (!styleOriginatedAnimation)
            continue;
        auto owningElement = styleOriginatedAnimation->owningElement();
        if (!owningElement || !owningElement->element.isShadowIncludingDescendantOf(&root))
            continue;

        if (RefPtr timeline = styleOriginatedAnimation->timeline())
            timeline->animationTimingDidChange(*styleOriginatedAnimation);
    }
}

// Document::keyframesRuleDidChange as it is today.
void DocumentAnimationLayer::keyframesRuleDidChange(Document& document, const String& name)
{
    for (auto& animation : WebAnimation::instances()) {
        CheckedPtr cssAnimation = dynamicDowncast<CSSAnimation>(animation.get());
        if (!cssAnimation || !cssAnimation->isRelevant())
            continue;

        if (cssAnimation->animationName() != name)
            continue;

        auto owningElement = cssAnimation->owningElement();
        if (!owningElement || !owningElement->element.isConnected() || &owningElement->element.document() != &document)
            continue;

        cssAnimation->keyframesRuleDidChange();
    }
}

// The backdrop half of Element::removeFromTopLayer, run while `element` is still in the top layer list.
void DocumentAnimationLayer::cancelBackdropAnimations(Element& element)
{
    if (CheckedPtr renderer = element.renderer()) {
        if (CheckedPtr backdrop = renderer->pseudoElementRenderer(PseudoElementType::Backdrop).get()) {
            if (auto styleable = Styleable::fromRenderer(*backdrop))
                styleable->cancelStyleOriginatedAnimations();
        }
    }
}

// G3 D1/O6: called by registerEngineDOMLayers() (Page::Page). Replaces P0's no-op of the same name.
void registerAnimationLayer()
{
    DOMLayerRegistry::registerAnimationLayer(DocumentAnimationLayer::singleton());
}

} // namespace WebCore
