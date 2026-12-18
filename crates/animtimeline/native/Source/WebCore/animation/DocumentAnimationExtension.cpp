// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "DocumentAnimationExtension.h"

#include "AnimationEffect.h"
#include "AnimationRenderServices.h"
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
#include "ScrollTimeline.h"
#include "ShadowRoot.h"
#include "StyleAdjuster.h"
#include "StyleAnimationCoordinator.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyleBase+SettersInlines.h"
#include "StyleOriginatedAnimation.h"
#include "StyleOriginatedTimelinesController.h"
#include "StyleResolver.h"
#include "Styleable.h"
#include "StyleableInlines.h"
#include "WebAnimation.h"
#include "WebAnimationUtilities.h"
#include <wtf/NeverDestroyed.h>
#include <wtf/SetForScope.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(DocumentAnimationExtension);
WTF_MAKE_TZONE_ALLOCATED_IMPL(ElementAnimationExtension);

static DocumentAnimationExtension::Resolver animationDocumentExistingResolver;
static DocumentAnimationExtension::Resolver animationDocumentEnsureResolver;
static ElementAnimationExtension::Resolver animationElementExistingResolver;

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

void DocumentAnimationExtension::setResolvers(Resolver existing, Resolver ensure)
{
    RELEASE_ASSERT(existing && ensure);
    ASSERT(!animationDocumentExistingResolver || animationDocumentExistingResolver == existing);
    ASSERT(!animationDocumentEnsureResolver || animationDocumentEnsureResolver == ensure);
    animationDocumentExistingResolver = existing;
    animationDocumentEnsureResolver = ensure;
}

DocumentAnimationExtension* DocumentAnimationExtension::resolve(Document& document)
{
    return animationDocumentExistingResolver ? animationDocumentExistingResolver(document) : nullptr;
}

DocumentAnimationExtension& DocumentAnimationExtension::ensure(Document& document)
{
    RELEASE_ASSERT(animationDocumentEnsureResolver);
    auto* extension = animationDocumentEnsureResolver(document);
    RELEASE_ASSERT(extension);
    return *extension;
}

// D1 stores all document animation state in the registered slot. Never call back into
// Document's forwarding accessors, including before registration.
DocumentTimeline& DocumentAnimationExtension::timeline(Document& document)
{
    return ensure(document).timeline();
}

AnimationTimelinesController& DocumentAnimationExtension::ensureTimelinesController(Document& document)
{
    return ensure(document).ensureTimelinesController();
}

StyleOriginatedTimelinesController& DocumentAnimationExtension::ensureStyleOriginatedTimelinesController(Document& document)
{
    return ensure(document).ensureStyleOriginatedTimelinesController();
}

DocumentTimeline* DocumentAnimationExtension::existingTimeline(Document& document)
{
    auto* extension = resolve(document);
    return extension ? extension->existingTimeline() : nullptr;
}

AnimationTimelinesController* DocumentAnimationExtension::timelinesController(Document& document)
{
    auto* extension = resolve(document);
    return extension ? extension->timelinesController() : nullptr;
}

StyleOriginatedTimelinesController* DocumentAnimationExtension::styleOriginatedTimelinesController(Document& document)
{
    auto* extension = resolve(document);
    return extension ? extension->styleOriginatedTimelinesController() : nullptr;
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

std::unique_ptr<const Style::ComputedStyle> ElementAnimationExtension::takeRendererFreeStyle(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
{
    return m_rendererFreeStyles.take(pseudoElementIdentifier);
}

void ElementAnimationExtension::setRendererFreeStyle(const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier, std::unique_ptr<const Style::ComputedStyle>&& style)
{
    if (style)
        m_rendererFreeStyles.set(pseudoElementIdentifier, WTF::move(style));
    else
        m_rendererFreeStyles.remove(pseudoElementIdentifier);
}

void ElementAnimationExtension::setResolver(Resolver resolver)
{
    ASSERT(resolver);
    ASSERT(!animationElementExistingResolver || animationElementExistingResolver == resolver);
    animationElementExistingResolver = resolver;
}

ElementAnimationExtension* ElementAnimationExtension::resolve(const Element& element)
{
    return animationElementExistingResolver ? animationElementExistingResolver(element) : nullptr;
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
    return &DocumentAnimationExtension::timeline(document);
}

// Document::matchingAnimations as it is today.
static Vector<Ref<WebAnimation>> animationLayerMatchingAnimations(Document& document, NOESCAPE const Function<bool(Element&)>& function)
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
    return animationLayerMatchingAnimations(document, [](Element& target) {
        return !target.containingShadowRoot();
    });
}

Vector<Ref<WebAnimation>> DocumentAnimationLayer::getAnimations(ShadowRoot& shadowRoot)
{
    return animationLayerMatchingAnimations(protect(shadowRoot.document()), [&](Element& target) {
        return target.containingShadowRoot() == &shadowRoot;
    });
}

// Queries never create a slot.
static KeyframeEffectStack* animationLayerKeyframeEffectStack(Element& element)
{
    if (auto* extension = ElementAnimationExtension::resolve(element)) {
        if (auto* animationData = extension->animationRareData({ }))
            return animationData->keyframeEffectStack();
    }
    return nullptr;
}

// Element::getAnimations as it is today.
Vector<Ref<WebAnimation>> DocumentAnimationLayer::getAnimations(Element& element, const std::optional<GetAnimationsOptions>& options)
{
    // If we are to return animations in the subtree, we can get all of the document's animations and filter
    // animations targeting that are not registered on this element, one of its pseudo elements or a child's
    // pseudo element.
    Ref document = element.document();
    if (options && options->subtree) {
        return animationLayerMatchingAnimations(document, [&](Element& target) {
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
    if (auto* effectStack = animationLayerKeyframeEffectStack(element)) {
        for (auto& effect : effectStack->sortedEffects()) {
            if (effect->animation()->isRelevant())
                animations.append(protect(*effect->animation()));
        }
    }
    return animations;
}

void DocumentAnimationLayer::elementWasRemoved(Element& element)
{
    StyleAnimationCoordinator::elementWasRemoved(Styleable::fromElement(element));
}

void DocumentAnimationLayer::detachFromDocument(Document& document)
{
    if (auto* extension = DocumentAnimationExtension::resolve(document))
        extension->detachFromDocument();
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
    if (AnimationRenderServices::singleton().hasBackdropBox(element))
        StyleAnimationCoordinator::cancelStyleOriginatedAnimations(Styleable { element, Style::PseudoElementIdentifier { PseudoElementType::Backdrop } });
}

// P0b (G4 P9): Styleable::viewportSizeDidChange as it was, over the element animation extension.
bool DocumentAnimationLayer::viewportSizeDidChange(Element& element, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
{
    auto* animations = element.animations(pseudoElementIdentifier);
    if (!animations)
        return false;
    bool changed = false;
    for (auto& animation : *animations) {
        RefPtr keyframeEffect = animation->keyframeEffect();
        if (keyframeEffect && keyframeEffect->blendingKeyframes().usesViewportUnits()) {
            if (RefPtr cssAnimation = dynamicDowncast<CSSAnimation>(animation))
                cssAnimation->keyframesRuleDidChange();
            else
                keyframeEffect->recomputeKeyframesAtNextOpportunity();
            changed = true;
        }
    }
    return changed;
}

// P0b (G4 P9): Styleable::queryContainerDidChange as it was.
void DocumentAnimationLayer::queryContainerDidChange(Element& element, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
{
    auto* animations = element.animations(pseudoElementIdentifier);
    if (!animations)
        return;
    for (auto& animation : *animations) {
        RefPtr keyframeEffect = animation->keyframeEffect();
        if (keyframeEffect && keyframeEffect->blendingKeyframes().usesContainerUnits()) {
            if (RefPtr cssAnimation = dynamicDowncast<CSSAnimation>(animation))
                cssAnimation->keyframesRuleDidChange();
            else
                keyframeEffect->recomputeKeyframesAtNextOpportunity();
        }
    }
}

// P0b (G4 cssstyle): the loop of Style::CustomPropertyRegistry::notifyAnimationsOfCustomPropertyRegistration, unchanged.
void DocumentAnimationLayer::customPropertyRegistrationDidChange(Document& document, const AtomString& name)
{
    for (auto& animation : WebAnimation::instances()) {
        if (RefPtr keyframeEffect = animation->keyframeEffect()) {
            if (RefPtr target = keyframeEffect->target()) {
                if (&target->document() == &document)
                    keyframeEffect->customPropertyRegistrationDidChange(name);
            }
        }
    }
}

static unsigned rendererFreeStyleAnimationDepth;

bool DocumentAnimationLayer::isAnimatingRendererFreeStyle()
{
    return rendererFreeStyleAnimationDepth;
}

// The animation steps of TreeResolver::createAnimatedElementUpdate (the style composer) for a style resolved without a
// render tree, in the same order: CSS transitions and timelines, then CSS animations, then every animation applied to
// a copy of the style. The before-change style is the style this function returned last time for the same element (a
// renderer's style otherwise). Not done here (docs/STUBS.md): starting styles (@starting-style), the cascade applied
// again after the animations (properties the cascade overrides, such as !important ones, stay animated), and the
// anchor positioning deferral (there is no layout).
ComputedStyleHandle DocumentAnimationLayer::animateRendererFreeStyle(Element& element, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier, ComputedStyleHandle&& resolvedStyleHandle, const Style::ResolutionContext& resolutionContext)
{
    std::unique_ptr<Style::ComputedStyle> resolvedStyle { resolvedStyleHandle.release() };
    if (!resolvedStyle)
        return { };

    SetForScope animating(rendererFreeStyleAnimationDepth, rendererFreeStyleAnimationDepth + 1);

    Ref document = element.document();
    Styleable styleable { element, pseudoElementIdentifier };
    auto& extension = static_cast<ElementAnimationExtension&>(element.ensureElementExtension(ElementExtensionSlot::Animation));
    // The style of the previous style change event: this one replaces it.
    auto oldStyle = extension.takeRendererFreeStyle(pseudoElementIdentifier);

    // An element in a display: none subtree (a pseudo-element's element counts) keeps no CSS animations.
    auto isInDisplayNoneTree = [&] {
        for (RefPtr ancestor = pseudoElementIdentifier ? &element : element.parentElementInComposedTree(); ancestor; ancestor = ancestor->parentElementInComposedTree()) {
            CheckedPtr ancestorStyle = ancestor->existingComputedStyle();
            if (ancestorStyle && ancestorStyle->display() == Style::DisplayType::None)
                return Style::IsInDisplayNoneTree::Yes;
        }
        return Style::IsInDisplayNoneTree::No;
    }();

    auto unanimatedDisplay = resolvedStyle->display();
    WeakStyleOriginatedAnimations newStyleOriginatedAnimations;
    bool updatesAnimations = document->backForwardCacheState() == Document::NotInBackForwardCache;

    // First, CSS transitions and timelines (not when printing).
    if (updatesAnimations && !document->printing()) {
        if (oldStyle && (!oldStyle->transitions().isInitial() || !resolvedStyle->transitions().isInitial()))
            StyleAnimationCoordinator::updateCSSTransitions(styleable, *oldStyle, *resolvedStyle, newStyleOriginatedAnimations);

        if ((oldStyle && !oldStyle->scrollTimelines().isInitial()) || !resolvedStyle->scrollTimelines().isInitial())
            StyleAnimationCoordinator::updateCSSScrollTimelines(styleable, oldStyle.get(), *resolvedStyle);

        if ((oldStyle && !oldStyle->viewTimelines().isInitial()) || !resolvedStyle->viewTimelines().isInitial())
            StyleAnimationCoordinator::updateCSSViewTimelines(styleable, oldStyle.get(), *resolvedStyle);

        if ((oldStyle && oldStyle->timelineScope().type != Style::NameScope::Type::None) || resolvedStyle->timelineScope().type != Style::NameScope::Type::None)
            DocumentAnimationExtension::ensureStyleOriginatedTimelinesController(document.get()).updateNamedTimelineMapForTimelineScope(resolvedStyle->timelineScope(), styleable);
    }

    // Then CSS animations, which CSS transitions read as they were at the previous style change event.
    if (updatesAnimations) {
        if ((oldStyle && !oldStyle->animations().isInitial()) || !resolvedStyle->animations().isInitial())
            StyleAnimationCoordinator::updateCSSAnimations(styleable, oldStyle.get(), *resolvedStyle, resolutionContext, newStyleOriginatedAnimations, isInDisplayNoneTree);
    }

    // Now every animation of the element, CSS animations and transitions included, applies to the style.
    auto animatedStyle = [&]() -> std::unique_ptr<Style::ComputedStyle> {
        if (!styleable.hasKeyframeEffects()) {
            styleable.setLastStyleChangeEventStyle(nullptr);
            styleable.setHasPropertiesOverridenAfterAnimation(false);
            return WTF::move(resolvedStyle);
        }

        auto previousLastStyleChangeEventStyle = styleable.lastStyleChangeEventStyle() ? Style::ComputedStyle::clonePtr(*styleable.lastStyleChangeEventStyle()) : nullptr;
        // Record the style prior to applying animations for this style change event.
        styleable.setLastStyleChangeEventStyle(Style::ComputedStyle::clonePtr(*resolvedStyle));

        HashSet<AnimatableCSSProperty> animatedProperties;
        auto animatedStyle = Style::ComputedStyle::clonePtr(*resolvedStyle);
        auto animationImpact = StyleAnimationCoordinator::applyKeyframeEffects(styleable, *animatedStyle, animatedProperties, previousLastStyleChangeEventStyle.get(), resolutionContext);

        if (*resolvedStyle == *animatedStyle && animationImpact.isEmpty() && previousLastStyleChangeEventStyle)
            return WTF::move(resolvedStyle);

        auto& parentStyle = resolutionContext.parentStyle ? *resolutionContext.parentStyle : Style::ComputedStyle::defaultStyleSingleton();
        Style::Adjuster adjuster(document, parentStyle, resolutionContext.parentBoxStyle, !pseudoElementIdentifier ? &element : nullptr, resolutionContext.session);
        adjuster.adjustAnimatedStyle(*animatedStyle, animationImpact);
        return animatedStyle;
    }();

    bool animationsAffectedDisplay = [&] {
        auto* keyframeEffectStack = styleable.keyframeEffectStack();
        if (!keyframeEffectStack)
            return false;
        if (unanimatedDisplay != animatedStyle->display())
            return true;
        return keyframeEffectStack->containsProperty(CSSPropertyDisplay);
    }();

    // An element that is not rendered (display: none, and it was not rendered before either) keeps no style-originated
    // animations: the ones created by this style change event are cancelled silently, as if never created.
    bool affectsRenderedSubtree = animatedStyle->display() != Style::DisplayType::None || (oldStyle && oldStyle->display() != Style::DisplayType::None) || element.rendererIsNeeded(*animatedStyle);
    if (!affectsRenderedSubtree && !animationsAffectedDisplay)
        StyleAnimationCoordinator::cancelStyleOriginatedAnimations(styleable, newStyleOriginatedAnimations);
    else if (!newStyleOriginatedAnimations.isEmpty()) {
        // Animation scheduling was paused for the animations created by this style change event: tell the timeline.
        if (RefPtr timeline = DocumentAnimationExtension::existingTimeline(document.get()))
            timeline->styleOriginatedAnimationsWereCreated();
    }

    if (animationsAffectedDisplay)
        animatedStyle->setHasDisplayAffectedByAnimations();

    extension.setRendererFreeStyle(pseudoElementIdentifier, Style::ComputedStyle::clonePtr(*animatedStyle));
    return ComputedStyleHandle { animatedStyle.release() };
}

// G3 D1/O6: called by registerEngineDOMLayers() (Page::Page). Replaces P0's no-op of the same name.
void registerAnimationLayer()
{
    DocumentAnimationExtension::setResolvers(
        [](Document& document) {
            return static_cast<DocumentAnimationExtension*>(document.extension(DocumentExtensionSlot::Animation));
        },
        [](Document& document) {
            return static_cast<DocumentAnimationExtension*>(document.ensureExtension(DocumentExtensionSlot::Animation));
        });
    // The element side: ElementRareData's Animation slot (N1). Existing-slot reads only; the slot is created by
    // Element::ensureAnimationRareData().
    ElementAnimationExtension::setResolver([](const Element& element) {
        return static_cast<ElementAnimationExtension*>(element.elementExtension(ElementExtensionSlot::Animation));
    });
    DOMLayerRegistry::registerAnimationLayer(DocumentAnimationLayer::singleton());
}

} // namespace WebCore

namespace WebCore {
AnimationTimelinesController& Document::ensureTimelinesController()
{
    return DocumentAnimationExtension::ensureTimelinesController(*this);
}

StyleOriginatedTimelinesController& Document::ensureStyleOriginatedTimelinesController()
{
    return DocumentAnimationExtension::ensureStyleOriginatedTimelinesController(*this);
}

DocumentTimeline& Document::timeline()
{
    auto* timeline = DOMLayerRegistry::animation().timeline(*this);
    RELEASE_ASSERT(timeline);
    return *timeline;
}

bool Document::hasProgressBasedScrollDrivenAnimation() const
{
    auto* extension = DocumentAnimationExtension::resolve(const_cast<Document&>(*this));
    return extension && extension->hasProgressBasedScrollDrivenAnimation();
}

Vector<Ref<WebAnimation>> Document::getAnimations()
{
    return DOMLayerRegistry::animation().getAnimations(*this);
}

Vector<Ref<WebAnimation>> Document::matchingAnimations(NOESCAPE const Function<bool(Element&)>& function)
{
    // For the list of animations to be current, we need to account for any pending CSS changes,
    // such as updates to CSS Animations and CSS Transitions. This requires updating layout as
    // well since resolving layout-dependent media queries could yield animations.
    if (RefPtr owner = ownerElement())
        protect(owner->document())->updateLayout();
    updateStyleIfNeeded();

    Vector<Ref<WebAnimation>> animations;

    auto effectCanBeListed = [&](AnimationEffect* effect) {
        if (auto* keyframeEffect = dynamicDowncast<KeyframeEffect>(effect)) {
            RefPtr target = keyframeEffect->target();
            return target && target->isConnected() && &target->document() == this && function(*target);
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

void Document::updateAnimationsAndSendEvents()
{
    RefPtr window = m_window;
    if (!window)
        return;

    if (CheckedPtr timelinesController = this->timelinesController())
        timelinesController->updateAnimationsAndSendEvents(window->frozenNowTimestamp());
}

void Document::updateStaleScrollTimelines()
{
    if (CheckedPtr timelinesController = this->timelinesController())
        timelinesController->updateStaleScrollTimelines();
}

#if ENABLE(THREADED_ANIMATIONS)
void Document::runPostRenderingUpdateAnimationTasks()
{
    if (CheckedPtr timelinesController = this->timelinesController())
        timelinesController->runPostRenderingUpdateTasks();
}

#endif

DocumentTimeline* Document::existingTimeline() const
{
    return DocumentAnimationExtension::existingTimeline(const_cast<Document&>(*this));
}

AnimationTimelinesController* Document::timelinesController() const
{
    return DocumentAnimationExtension::timelinesController(const_cast<Document&>(*this));
}

StyleOriginatedTimelinesController* Document::styleOriginatedTimelinesController()
{
    return DocumentAnimationExtension::styleOriginatedTimelinesController(*this);
}

}
