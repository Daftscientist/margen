// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "DocumentAnimationExtension.h"

#include "AnimationEffect.h"
#include "AnimationRenderServices.h"
#include "AnimationTimelinesController.h"
#include "CSSAnimation.h"
#include "CSSStyleSheet.h"
#include "ComposedTreeIterator.h"
#include "ContainerNodeInlines.h"
#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"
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
#include "PropertyCascade.h"
#include "RendererFreeDocumentUpdateDriver.h"
#include "ResolvedStyle.h"
#include "StyleAnimationCoordinator.h"
#include "StyleBuilder.h"
#include "StyleBuilderState.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyleBase+SettersInlines.h"
#include "StyleDocumentScope.h"
#include "StyleOriginatedAnimation.h"
#include "StyleOriginatedTimelinesController.h"
#include "StylePropertiesInlines.h"
#include "StyleResolver.h"
#include "StyleRule.h"
#include "StyleScope.h"
#include "StyleSheetContents.h"
#include "Styleable.h"
#include "StyleableInlines.h"
#include "StyledElement.h"
#include "TypedElementDescendantIteratorInlines.h"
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

bool DocumentAnimationExtension::runsAnimations(Document& document)
{
    auto* extension = resolve(document);
    return !extension || extension->m_runsAnimations;
}

void DocumentAnimationExtension::setRunsAnimations(Document& document, bool runs)
{
    if (runsAnimations(document) != runs)
        ensure(document).m_runsAnimations = runs;
}

bool DocumentAnimationExtension::keepsLayout(Document& document)
{
    auto* extension = resolve(document);
    return extension && extension->m_keepsLayout;
}

void DocumentAnimationExtension::setKeepsLayout(Document& document, bool keeps)
{
    if (keepsLayout(document) != keeps)
        ensure(document).m_keepsLayout = keeps;
}

// The pseudo-elements that a style change event of an element's document resolves with the element, as the style tree resolver
// does for a rendered document: those that have a box of their own, those that style a part of the element's text, and the
// ones that were read before (::selection and the other highlights, for example, are only resolved when somebody asks).
static Vector<Style::PseudoElementIdentifier> pseudoElementsToResolve(const Element& element, const Style::ComputedStyle& elementStyle)
{
    Vector<Style::PseudoElementIdentifier> identifiers;
    auto append = [&](PseudoElementType type) {
        if (elementStyle.hasPseudoStyle(type))
            identifiers.append({ type });
    };
    if (elementStyle.display().isListItemType())
        append(PseudoElementType::Marker);
    append(PseudoElementType::Before);
    append(PseudoElementType::After);
    append(PseudoElementType::FirstLine);
    append(PseudoElementType::FirstLetter);
    if (element.isInTopLayer())
        append(PseudoElementType::Backdrop);
    if (auto* extension = ElementAnimationExtension::resolve(element)) {
        for (auto& identifier : extension->pseudoElementsWithRendererFreeStyle()) {
            if (Style::isHighlightPseudoElement(identifier.type) && elementStyle.hasPseudoStyle(identifier.type))
                identifiers.append(identifier);
        }
    }
    return identifiers;
}

// The element is not displayed any more, or not in the document: it and its pseudo-elements keep no CSS animation or
// transition, and their style of before starts no transition when they are displayed again.
enum class ForgetFor : bool { ElementAndPseudoElements, PseudoElements };
static void forgetAnimatedStyles(Element& element, ForgetFor forgetFor = ForgetFor::ElementAndPseudoElements)
{
    auto* extension = ElementAnimationExtension::resolve(element);
    if (!extension)
        return;
    for (auto& identifier : extension->animatedPseudoElements()) {
        if (forgetFor == ForgetFor::PseudoElements && !identifier)
            continue;
        Styleable styleable { element, identifier };
        if (styleable.animations())
            StyleAnimationCoordinator::cancelStyleOriginatedAnimations(styleable);
        if (styleable.lastStyleChangeEventStyle())
            styleable.setLastStyleChangeEventStyle(nullptr);
    }
    if (forgetFor == ForgetFor::ElementAndPseudoElements) {
        extension->clearRendererFreeStyles();
        return;
    }
    for (auto& identifier : extension->pseudoElementsWithRendererFreeStyle())
        extension->takeRendererFreeStyle(identifier);
}

// What the teardown of renderers does in a document that the style composer drives, for what is in an element with display: none: its
// pseudo-elements and its descendants. An animation of the element itself may be the one that hides or shows it.
static void cancelAnimationsInUndisplayedElement(Element& undisplayed)
{
    forgetAnimatedStyles(undisplayed, ForgetFor::PseudoElements);
    for (auto& node : composedTreeDescendants(undisplayed)) {
        if (RefPtr element = dynamicDowncast<Element>(node))
            forgetAnimatedStyles(*element);
    }
}

void DocumentAnimationExtension::resolveStyle(Document& document)
{
    if (!isRendererFree(document)) {
        document.updateStyleIfNeeded();
        return;
    }

    auto& style = DOMLayerRegistry::style();
    auto& extension = ensure(document);
    SetForScope resolving(extension.m_isResolvingStyle, true);
    // Set before: what changes a style meanwhile leaves it out of date.
    extension.m_resolvedStyleGeneration = style.computedStyleGeneration(document);
    auto descendants = composedTreeDescendants(document);
    for (auto it = descendants.begin(), end = descendants.end(); it != end;) {
        RefPtr element = dynamicDowncast<Element>(*it);
        if (!element) {
            it.traverseNext();
            continue;
        }
        // What the style says is read at once: an animation that starts or is cancelled below replaces the style itself.
        std::optional<Vector<Style::PseudoElementIdentifier>> pseudoElementsIfDisplayed;
        if (element->isConnected()) {
            CheckedPtr computedStyle = style.resolveComputedStyle(*element, ResolveComputedStyleMode::Normal);
            if (computedStyle && computedStyle->display() != Style::DisplayType::None)
                pseudoElementsIfDisplayed = pseudoElementsToResolve(*element, *computedStyle);
        }
        if (!pseudoElementsIfDisplayed) {
            cancelAnimationsInUndisplayedElement(*element);
            it.traverseNextSkippingChildren();
            continue;
        }
        for (auto& identifier : *pseudoElementsIfDisplayed)
            element->computedStyle(identifier);
        it.traverseNext();
    }
    // An animation whose animation-timeline names a timeline waits until every style is known: only then is it certain
    // that no element has a timeline of that name, and the animation has none.
    extension.documentDidResolveStyle();
    extension.forgetInheritedAfterChangeStyles();
}

bool DocumentAnimationExtension::styleChangeEventIsDue(Document& document)
{
    // A document whose time a host moves gets the event; one that nothing drives (DOMImplementation.createHTMLDocument()) is
    // not displayed and has no animations of its style.
    auto* extension = resolve(document);
    if (!isRendererFree(document) || !extension || !extension->m_timelinesController || !extension->m_timelinesController->isDrivenByHost())
        return false;
    // A program that reads many animations asks many times; there is nothing to do while no style can have changed. Nor
    // while the styles are being resolved: the event is going on.
    return !extension->m_isResolvingStyle && extension->m_resolvedStyleGeneration != DOMLayerRegistry::style().computedStyleGeneration(document);
}

static bool namesAnimation(const StyleProperties& properties)
{
    for (auto property : properties) {
        switch (property.id()) {
        case CSSPropertyTransitionDuration:
        case CSSPropertyTransitionDelay:
        case CSSPropertyAnimationName:
        case CSSPropertyScrollTimelineName:
        case CSSPropertyViewTimelineName:
        case CSSPropertyTimelineScope:
            return true;
        default:
            break;
        }
    }
    return false;
}

bool DocumentAnimationExtension::searchStyle(const StyleProperties& properties)
{
    ++m_searchedStyleCount;
    if (!namesAnimation(properties))
        return false;
    m_stylesNameAnimation = StylesNameAnimation::Yes;
    return true;
}

// Rules that do not apply now (a media query, for example) count too: they may apply after the next change.
bool DocumentAnimationExtension::searchStyleSheets(const Vector<Ref<CSSStyleSheet>>& styleSheets)
{
    return std::ranges::any_of(styleSheets, [&](auto& styleSheet) {
        return protect(styleSheet->contents())->traverseRules([&](const StyleRuleBase& rule) {
            if (auto* styleRule = dynamicDowncast<StyleRule>(rule))
                return searchStyle(styleRule->properties());
            if (auto* nestedDeclarations = dynamicDowncast<StyleRuleNestedDeclarations>(rule))
                return searchStyle(nestedDeclarations->properties());
            return false;
        });
    });
}

bool DocumentAnimationExtension::searchInlineStyles(ContainerNode& root)
{
    for (Ref element : descendantsOfType<Element>(root)) {
        RefPtr styledElement = dynamicDowncast<StyledElement>(element);
        if (!styledElement)
            continue;
        if (RefPtr inlineStyle = styledElement->inlineStyle(); inlineStyle && searchStyle(*inlineStyle))
            return true;
    }
    return false;
}

bool DocumentAnimationExtension::mayHaveStyleOriginatedAnimations(Document& document)
{
    // A change of a style sheet waits until somebody asks for a style. This brings the active style sheets up to date, and with them
    // the answer (activeStyleSheetsDidChange()).
    DOMLayerRegistry::style().computedStyleGeneration(document);

    auto& extension = ensure(document);
    if (extension.m_stylesNameAnimation == StylesNameAnimation::Unknown) {
        extension.m_stylesNameAnimation = StylesNameAnimation::No;
        if (extension.searchStyleSheets(Style::documentScope(document).activeStyleSheets()) || extension.searchInlineStyles(document))
            return true;
        for (Ref constShadowRoot : document.inDocumentShadowRoots()) {
            auto& shadowRoot = const_cast<ShadowRoot&>(constShadowRoot.get());
            if (extension.searchStyleSheets(shadowRoot.styleScope().activeStyleSheets()) || extension.searchInlineStyles(shadowRoot))
                return true;
        }
    }
    return extension.m_stylesNameAnimation == StylesNameAnimation::Yes;
}

uint64_t DocumentAnimationExtension::searchedStyleCount(Document& document)
{
    auto* extension = resolve(document);
    return extension ? extension->m_searchedStyleCount : 0;
}

DocumentAnimationExtension* DocumentAnimationExtension::extensionToSearchNewStyles(Document& document)
{
    auto* extension = resolve(document);
    return extension && extension->m_stylesNameAnimation == StylesNameAnimation::No ? extension : nullptr;
}

ComputedStyleHandle DocumentAnimationExtension::resolveStyleOfDocumentAndElement(Element& element)
{
    Ref document = element.document();
    // Also for the read below: what an animation that ends during the event changes waits for the next one.
    SetForScope resolving(ensure(document).m_isResolvingStyle, true);
    resolveStyle(document);
    CheckedPtr style = DOMLayerRegistry::style().resolveComputedStyle(element, ResolveComputedStyleMode::Normal);
    return ComputedStyleHandle { style ? Style::ComputedStyle::clonePtr(*style).release() : nullptr };
}

void DocumentAnimationExtension::didInheritAfterChangeStyle(Element& element)
{
    ensure(element.document()).m_elementsWithInheritedAfterChangeStyle.append(element);
}

void DocumentAnimationExtension::forgetInheritedAfterChangeStyles()
{
    for (auto& weakElement : std::exchange(m_elementsWithInheritedAfterChangeStyle, { })) {
        if (RefPtr element = weakElement.get(); element && !element->hasKeyframeEffects({ }))
            element->setLastStyleChangeEventStyle({ }, nullptr);
    }
}

void DocumentAnimationExtension::updateStyle(Document& document)
{
    if (!isRendererFree(document) || styleChangeEventIsDue(document))
        resolveStyle(document);
}

void DocumentAnimationExtension::updateFromHost(Document& document, ReducedResolutionSeconds time)
{
    auto& extension = ensure(document);
    CheckedRef controller = extension.ensureTimelinesController();
    controller->updateAnimationsAndSendEventsFromHost(time);
    resolveStyle(document);

    if (controller->hasProgressBasedTimeline() || !extension.m_effectsThatDependOnReferenceBox.isEmptyIgnoringNullReferences()) {
        document.updateLayoutIgnorePendingStylesheets();
        controller->updateAllScrollTimelines();
        extension.invalidateEffectsWithChangedReferenceBox();
        updateStyle(document);
    }

    controller->runPendingAnimationsTaskFromHost();
}

void DocumentAnimationExtension::effectDependsOnReferenceBox(Document& document, KeyframeEffect& effect)
{
    ensure(document).m_effectsThatDependOnReferenceBox.add(effect);
}

bool DocumentAnimationExtension::invalidateEffectsWithChangedReferenceBox()
{
    bool anyChanged = false;
    for (Ref effect : copyToVectorOf<Ref<AnimationEffect>>(m_effectsThatDependOnReferenceBox)) {
        Ref keyframeEffect = downcast<KeyframeEffect>(effect.get());
        if (!keyframeEffect->referenceBoxSizeDidChange())
            continue;
        keyframeEffect->invalidate();
        anyChanged = true;
    }
    return anyChanged;
}

void DocumentAnimationExtension::geometryDidChange(Document& document)
{
    auto* extension = resolve(document);
    if (!extension)
        return;
    bool anyEffectChanged = extension->invalidateEffectsWithChangedReferenceBox();
    if (CheckedPtr controller = extension->timelinesController(); controller && (anyEffectChanged || controller->hasProgressBasedTimeline()))
        controller->geometryDidChange();
}

void DocumentAnimationExtension::animatedStyleDidChange(Document& document)
{
    if (auto* extension = resolve(document))
        extension->m_resolvedStyleGeneration = std::nullopt;
}

// The style change event getAnimations() makes first, so that the list has the animations of the style as it is now.
static void updateStyleForAnimationList(Document& document)
{
    if (RefPtr owner = document.ownerElement())
        protect(owner->document())->updateLayout();
    DocumentAnimationExtension::updateStyle(document);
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

Vector<std::optional<Style::PseudoElementIdentifier>> ElementAnimationExtension::animatedPseudoElements() const
{
    return copyToVector(m_animationRareData.keys());
}

Vector<Style::PseudoElementIdentifier> ElementAnimationExtension::pseudoElementsWithRendererFreeStyle() const
{
    Vector<Style::PseudoElementIdentifier> identifiers;
    for (auto& identifier : m_rendererFreeStyles.keys()) {
        if (identifier)
            identifiers.append(*identifier);
    }
    return identifiers;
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
    updateStyleForAnimationList(document);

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
    updateStyleForAnimationList(document);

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
    // Without the style composer no teardown of renderers ends the animations of its pseudo-elements. An element that is put back, or moved,
    // starts no transition from the style it had before.
    if (isRendererFree(element.document()))
        forgetAnimatedStyles(element);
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
    Style::PseudoElementIdentifier backdrop { PseudoElementType::Backdrop };
    bool rendererFree = isRendererFree(element.document());
    // In a program made from the crates nothing knows which boxes there are, also not in a document that was laid out.
    if (rendererFree || !element.document().windowServices() || AnimationRenderServices::singleton().hasBackdropBox(element))
        StyleAnimationCoordinator::cancelStyleOriginatedAnimations(Styleable { element, backdrop });
    // The next backdrop of the element is a new one.
    if (auto* extension = ElementAnimationExtension::resolve(element); extension && rendererFree)
        extension->setRendererFreeStyle(backdrop, nullptr);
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

void DocumentAnimationLayer::inlineStyleDidChange(StyledElement& element)
{
    if (auto* extension = DocumentAnimationExtension::extensionToSearchNewStyles(protect(element.document()))) {
        if (RefPtr inlineStyle = element.inlineStyle())
            extension->searchStyle(*inlineStyle);
    }
}

void DocumentAnimationLayer::activeStyleSheetsDidChange(Document& document, const Vector<Ref<CSSStyleSheet>>& styleSheets)
{
    if (auto* extension = DocumentAnimationExtension::extensionToSearchNewStyles(document))
        extension->searchStyleSheets(styleSheets);
}

void DocumentAnimationLayer::shadowRootWasInserted(ShadowRoot& shadowRoot)
{
    // The elements in it say themselves that they were inserted.
    if (auto* extension = DocumentAnimationExtension::extensionToSearchNewStyles(protect(shadowRoot.document())))
        extension->searchStyleSheets(shadowRoot.styleScope().activeStyleSheets());
}

static unsigned rendererFreeStyleAnimationDepth;

bool DocumentAnimationLayer::isAnimatingRendererFreeStyle()
{
    return rendererFreeStyleAnimationDepth;
}

// What the cascade decided for an element or pseudo-element, which the style the host asked for does not carry: the
// animation steps below re-resolve it to get the declarations that were matched (the matched declarations cache makes that
// cheap), as the style tree resolver has them with the style it resolved.
static std::optional<Style::ResolvedStyle> resolveAgainForCascade(Element& element, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier, const Style::ResolutionContext& resolutionContext)
{
    Ref resolver = element.styleResolver();
    if (pseudoElementIdentifier)
        return resolver->styleForPseudoElement(element, { *pseudoElementIdentifier }, resolutionContext);
    return resolver->styleForElement(element, resolutionContext);
}

// The style of an element or pseudo-element made again on top of its parent's after-change style, which has the values that
// the parent's transitions lead to and not those they have now (TreeResolver::resolveAgainInDifferentContext).
static std::unique_ptr<Style::ComputedStyle> resolveOnAfterChangeStyleOfParent(Element& element, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier, const Style::ComputedStyle& resolvedStyle, const Style::MatchResult& matchResult, OptionSet<Style::PropertyCascade::PropertyType> properties, const Style::ResolutionContext& resolutionContext)
{
    const Style::ComputedStyle* parentStyle = resolutionContext.parentStyle;
    // The parent of a pseudo-element is its element.
    RefPtr<Element> parentElement = pseudoElementIdentifier ? RefPtr<Element> { &element } : RefPtr<Element> { element.parentElementInComposedTree() };
    if (parentElement) {
        if (auto* afterChangeStyle = parentElement->lastStyleChangeEventStyle({ }))
            parentStyle = afterChangeStyle;
    }
    if (!parentStyle)
        return nullptr;

    Ref document = element.document();
    auto style = Style::ComputedStyle::createPtr();
    style->inheritFrom(*parentStyle);
    style->setPseudoElementIdentifier(resolvedStyle.pseudoElementIdentifier());
    style->copyPseudoElementBitsFrom(resolvedStyle);

    Style::BuilderContext builderContext { document.get(), parentStyle, resolutionContext.documentElementStyle, &element, resolutionContext.session };
    Style::Builder builder { *style, WTF::move(builderContext), matchResult, { properties } };
    builder.applyAllProperties();

    if (style->display() == Style::DisplayType::None)
        return nullptr;

    Style::Adjuster adjuster(document, *parentStyle, resolutionContext.parentBoxStyle, !pseudoElementIdentifier ? &element : nullptr, resolutionContext.session);
    adjuster.adjust(*style);
    return style;
}

// The style an element would have if its @starting-style rules applied (TreeResolver::resolveStartingStyle): the whole
// cascade again, with the starting style declarations included. "Starting style inherits from the parent's after-change style
// just like after-change style does."
static std::unique_ptr<Style::ComputedStyle> resolveStartingStyle(Element& element, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier, const Style::ComputedStyle& resolvedStyle, const Style::ResolutionContext& resolutionContext)
{
    if (!element.styleResolver().usesStartingStyleRules())
        return nullptr;

    auto resolved = resolveAgainForCascade(element, pseudoElementIdentifier, resolutionContext);
    if (!resolved || !resolved->matchResult || !resolved->matchResult->hasStartingStyle)
        return nullptr;
    return resolveOnAfterChangeStyleOfParent(element, pseudoElementIdentifier, resolvedStyle, *resolved->matchResult, Style::PropertyCascade::startingStylePropertyTypes(), resolutionContext);
}

// The after-change style of an element that has no animations of its own but inherits from one that has
// (TreeResolver::resolveAfterChangeStyleForNonAnimated). Only the starting styles of its descendants need it.
static std::unique_ptr<Style::ComputedStyle> resolveInheritedAfterChangeStyle(Element& element, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier, const Style::ComputedStyle& resolvedStyle, const Style::ResolutionContext& resolutionContext)
{
    if (pseudoElementIdentifier || !element.styleResolver().usesStartingStyleRules())
        return nullptr;
    RefPtr parentElement = element.parentElementInComposedTree();
    if (!parentElement || !parentElement->lastStyleChangeEventStyle({ }))
        return nullptr;

    auto resolved = resolveAgainForCascade(element, pseudoElementIdentifier, resolutionContext);
    if (!resolved || !resolved->matchResult)
        return nullptr;
    return resolveOnAfterChangeStyleOfParent(element, pseudoElementIdentifier, resolvedStyle, *resolved->matchResult, Style::PropertyCascade::normalPropertyTypes(), resolutionContext);
}

// Which animations animate each property, for the cascade that follows them (the style tree resolver's
// animatedPropertySources).
static HashMap<AnimatableCSSProperty, EnumSet<Style::PropertyCascade::AnimationSource>> animatedPropertySources(const Styleable& styleable, const HashSet<AnimatableCSSProperty>& animatedProperties)
{
    HashMap<AnimatableCSSProperty, EnumSet<Style::PropertyCascade::AnimationSource>> result;
    for (auto& property : animatedProperties)
        result.add(property, Style::PropertyCascade::AnimationSource::CSSAnimation);
    if (auto* runningTransitionsByProperty = styleable.runningTransitionsByProperty()) {
        for (auto& property : runningTransitionsByProperty->keys()) {
            auto& sources = result.add(property, EnumSet<Style::PropertyCascade::AnimationSource> { }).iterator->value;
            sources.add(Style::PropertyCascade::AnimationSource::CSSTransition);
        }
    }
    return result;
}

// The cascade applied again on top of the animated values (TreeResolver::applyCascadeAfterAnimation): the declarations that
// win over animations (!important ones) take their values back, and the properties that depend on animated values (em
// units on an animated font-size, calc() with currentcolor) are computed from them. Returns the animated properties that
// the cascade took back.
static HashSet<AnimatableCSSProperty> applyCascadeAfterAnimation(Style::ComputedStyle& animatedStyle, const HashMap<AnimatableCSSProperty, EnumSet<Style::PropertyCascade::AnimationSource>>& animatedProperties, const Style::MatchResult& matchResult, Element& element, const Style::ResolutionContext& resolutionContext)
{
    Style::BuilderContext builderContext { protect(element.document()), resolutionContext.parentStyle, resolutionContext.documentElementStyle, &element, resolutionContext.session };
    Style::Builder builder { animatedStyle, WTF::move(builderContext), matchResult, { Style::PropertyCascade::PropertyType::AfterAnimation }, &animatedProperties };
    builder.applyAllProperties();
    return builder.overriddenAnimatedProperties();
}

// The animation steps of TreeResolver::createAnimatedElementUpdate (the style composer) for a style resolved without a
// render tree, in the same order: CSS transitions and timelines, then CSS animations, then every animation applied to
// a copy of the style, then the cascade that follows animations. The before-change style is the style this function
// returned last time for the same element (a renderer's style otherwise), and the starting style (@starting-style) for an
// element that had none. The composer also holds back the animations of an element whose anchor it still looks for; there
// are no anchors without a layout.
//
// The first style read after a change is a style change event of the whole document, as in a browser: the styles of all other
// elements are resolved with it, so that their transitions start now too.
ComputedStyleHandle DocumentAnimationLayer::animateRendererFreeStyle(Element& element, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier, ComputedStyleHandle&& resolvedStyleHandle, const Style::ResolutionContext& resolutionContext)
{
    if (!DocumentAnimationExtension::runsAnimations(element.document()))
        return WTF::move(resolvedStyleHandle);

    std::unique_ptr<Style::ComputedStyle> resolvedStyle { resolvedStyleHandle.release() };
    if (!resolvedStyle)
        return { };

    // Nothing here depends on the styles that the caller holds after this: the document's are replaced, never dropped, while a
    // style is being resolved. A pseudo-element is only read after its element, which has had the event.
    Ref elementDocument = element.document();
    if (!rendererFreeStyleAnimationDepth && !pseudoElementIdentifier && DocumentAnimationExtension::styleChangeEventIsDue(elementDocument) && DocumentAnimationExtension::mayHaveStyleOriginatedAnimations(elementDocument)) {
        if (auto style = DocumentAnimationExtension::resolveStyleOfDocumentAndElement(element))
            return style;
    }

    SetForScope animating(rendererFreeStyleAnimationDepth, rendererFreeStyleAnimationDepth + 1);

    Ref document = element.document();
    Styleable styleable { element, pseudoElementIdentifier };
    auto& extension = static_cast<ElementAnimationExtension&>(element.ensureElementExtension(ElementExtensionSlot::Animation));
    // The style of the previous style change event: this one replaces it.
    auto oldStyle = extension.takeRendererFreeStyle(pseudoElementIdentifier);

    // An element in a display: none subtree (a pseudo-element's element counts) keeps no CSS animations.
    auto isInDisplayNoneTree = [&] {
        for (RefPtr<Element> ancestor = pseudoElementIdentifier ? RefPtr<Element> { &element } : RefPtr<Element> { element.parentElementInComposedTree() }; ancestor; ancestor = ancestor->parentElementInComposedTree()) {
            CheckedPtr ancestorStyle = ancestor->existingComputedStyle();
            if (ancestorStyle && ancestorStyle->display() == Style::DisplayType::None)
                return Style::IsInDisplayNoneTree::Yes;
        }
        return Style::IsInDisplayNoneTree::No;
    }();

    // An element that was not displayed has no before-change style (in a document with a render tree it had no renderer to
    // take one from): it starts from its @starting-style, if it has one, and not from what it was while hidden.
    if (oldStyle && (oldStyle->display() == Style::DisplayType::None || isInDisplayNoneTree == Style::IsInDisplayNoneTree::Yes))
        oldStyle = nullptr;

    auto unanimatedDisplay = resolvedStyle->display();
    WeakStyleOriginatedAnimations newStyleOriginatedAnimations;
    bool updatesAnimations = document->backForwardCacheState() == Document::NotInBackForwardCache;

    // "If an element does not have a before-change style for a given style change event, the starting style is used instead."
    // https://drafts.csswg.org/css-transitions-2/#at-ruledef-starting-style
    std::unique_ptr<Style::ComputedStyle> startingStyle;
    if (!oldStyle && isInDisplayNoneTree == Style::IsInDisplayNoneTree::No && !resolvedStyle->transitions().isInitial())
        startingStyle = resolveStartingStyle(element, pseudoElementIdentifier, *resolvedStyle, resolutionContext);
    const Style::ComputedStyle* beforeChangeStyle = oldStyle ? oldStyle.get() : startingStyle.get();

    // First, CSS transitions and timelines (not when printing).
    if (updatesAnimations && !document->printing()) {
        if (beforeChangeStyle && (!beforeChangeStyle->transitions().isInitial() || !resolvedStyle->transitions().isInitial()))
            StyleAnimationCoordinator::updateCSSTransitions(styleable, *beforeChangeStyle, *resolvedStyle, newStyleOriginatedAnimations);

        if ((oldStyle && !oldStyle->scrollTimelines().isInitial()) || !resolvedStyle->scrollTimelines().isInitial())
            StyleAnimationCoordinator::updateCSSScrollTimelines(styleable, oldStyle.get(), *resolvedStyle);

        if ((oldStyle && !oldStyle->viewTimelines().isInitial()) || !resolvedStyle->viewTimelines().isInitial())
            StyleAnimationCoordinator::updateCSSViewTimelines(styleable, oldStyle.get(), *resolvedStyle);

        if ((oldStyle && oldStyle->timelineScope().type != Style::NameScope::Type::None) || resolvedStyle->timelineScope().type != Style::NameScope::Type::None)
            DocumentAnimationExtension::ensureStyleOriginatedTimelinesController(document).updateNamedTimelineMapForTimelineScope(resolvedStyle->timelineScope(), styleable);
    }

    // Then CSS animations, which CSS transitions read as they were at the previous style change event.
    if (updatesAnimations) {
        if ((beforeChangeStyle && !beforeChangeStyle->animations().isInitial()) || !resolvedStyle->animations().isInitial())
            StyleAnimationCoordinator::updateCSSAnimations(styleable, beforeChangeStyle, *resolvedStyle, resolutionContext, newStyleOriginatedAnimations, isInDisplayNoneTree);
    }

    // Now every animation of the element, CSS animations and transitions included, applies to the style.
    auto animatedStyle = [&]() -> std::unique_ptr<Style::ComputedStyle> {
        if (!styleable.hasKeyframeEffects()) {
            auto afterChangeStyle = resolveInheritedAfterChangeStyle(element, pseudoElementIdentifier, *resolvedStyle, resolutionContext);
            if (afterChangeStyle)
                DocumentAnimationExtension::didInheritAfterChangeStyle(element);
            styleable.setLastStyleChangeEventStyle(WTF::move(afterChangeStyle));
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

        // The cascade may override animated properties (!important declarations win over animations) and have
        // dependencies to the animated values.
        if (auto resolved = resolveAgainForCascade(element, pseudoElementIdentifier, resolutionContext); resolved && resolved->matchResult) {
            auto overriddenAnimatedProperties = applyCascadeAfterAnimation(*animatedStyle, animatedPropertySources(styleable, animatedProperties), *resolved->matchResult, element, resolutionContext);
            ASSERT(styleable.keyframeEffectStack());
            styleable.keyframeEffectStack()->cascadeDidOverrideProperties(overriddenAnimatedProperties, document);
            styleable.setHasPropertiesOverridenAfterAnimation(!overriddenAnimatedProperties.isEmpty());
        }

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

    if (isInDisplayNoneTree == Style::IsInDisplayNoneTree::No)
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
